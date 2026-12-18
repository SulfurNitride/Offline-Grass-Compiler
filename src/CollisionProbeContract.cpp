#include "CollisionProbeContract.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstring>
#include <limits>

namespace grass_oracle::collision_probe
{
    namespace
    {
        constexpr std::uint64_t kSetRotationQuaternionHelperRva = 0x0A89B70u;
        constexpr std::uint64_t kSetRotationPostCallRva = 0x0BE6603u;
        constexpr std::array<std::uint32_t, 64> kRoundConstants{
            0x428A2F98u, 0x71374491u, 0xB5C0FBCFu, 0xE9B5DBA5u,
            0x3956C25Bu, 0x59F111F1u, 0x923F82A4u, 0xAB1C5ED5u,
            0xD807AA98u, 0x12835B01u, 0x243185BEu, 0x550C7DC3u,
            0x72BE5D74u, 0x80DEB1FEu, 0x9BDC06A7u, 0xC19BF174u,
            0xE49B69C1u, 0xEFBE4786u, 0x0FC19DC6u, 0x240CA1CCu,
            0x2DE92C6Fu, 0x4A7484AAu, 0x5CB0A9DCu, 0x76F988DAu,
            0x983E5152u, 0xA831C66Du, 0xB00327C8u, 0xBF597FC7u,
            0xC6E00BF3u, 0xD5A79147u, 0x06CA6351u, 0x14292967u,
            0x27B70A85u, 0x2E1B2138u, 0x4D2C6DFCu, 0x53380D13u,
            0x650A7354u, 0x766A0ABBu, 0x81C2C92Eu, 0x92722C85u,
            0xA2BFE8A1u, 0xA81A664Bu, 0xC24B8B70u, 0xC76C51A3u,
            0xD192E819u, 0xD6990624u, 0xF40E3585u, 0x106AA070u,
            0x19A4C116u, 0x1E376C08u, 0x2748774Cu, 0x34B0BCB5u,
            0x391C0CB3u, 0x4ED8AA4Au, 0x5B9CCA4Fu, 0x682E6FF3u,
            0x748F82EEu, 0x78A5636Fu, 0x84C87814u, 0x8CC70208u,
            0x90BEFFFAu, 0xA4506CEBu, 0xBEF9A3F7u, 0xC67178F2u,
        };

        constexpr std::array<std::uint32_t, 8> kInitialHash{
            0x6A09E667u, 0xBB67AE85u, 0x3C6EF372u, 0xA54FF53Au,
            0x510E527Fu, 0x9B05688Cu, 0x1F83D9ABu, 0x5BE0CD19u,
        };

        constexpr std::uint32_t RotateRight(
            std::uint32_t value,
            unsigned int amount) noexcept
        {
            return (value >> amount) | (value << (32u - amount));
        }

        constexpr std::uint32_t Ch(
            std::uint32_t x,
            std::uint32_t y,
            std::uint32_t z) noexcept
        {
            return (x & y) ^ (~x & z);
        }

        constexpr std::uint32_t Maj(
            std::uint32_t x,
            std::uint32_t y,
            std::uint32_t z) noexcept
        {
            return (x & y) ^ (x & z) ^ (y & z);
        }

        constexpr std::uint32_t Sigma0(std::uint32_t x) noexcept
        {
            return RotateRight(x, 2u) ^ RotateRight(x, 13u) ^
                RotateRight(x, 22u);
        }

        constexpr std::uint32_t Sigma1(std::uint32_t x) noexcept
        {
            return RotateRight(x, 6u) ^ RotateRight(x, 11u) ^
                RotateRight(x, 25u);
        }

        constexpr std::uint32_t Gamma0(std::uint32_t x) noexcept
        {
            return RotateRight(x, 7u) ^ RotateRight(x, 18u) ^ (x >> 3u);
        }

        constexpr std::uint32_t Gamma1(std::uint32_t x) noexcept
        {
            return RotateRight(x, 17u) ^ RotateRight(x, 19u) ^ (x >> 10u);
        }

        class Sha256
        {
        public:
            Sha256() noexcept : state_(kInitialHash) {}

            void Update(std::span<const std::byte> bytes) noexcept
            {
                for (const auto byte : bytes) {
                    buffer_[bufferSize_++] = std::to_integer<std::uint8_t>(byte);
                    if (bufferSize_ == buffer_.size()) {
                        Transform(buffer_);
                        bufferSize_ = 0u;
                    }
                }
                bitCount_ += static_cast<std::uint64_t>(bytes.size()) * 8u;
            }

            [[nodiscard]] std::array<std::uint8_t, 32> Final() noexcept
            {
                buffer_[bufferSize_++] = 0x80u;
                if (bufferSize_ > 56u) {
                    while (bufferSize_ < buffer_.size()) {
                        buffer_[bufferSize_++] = 0u;
                    }
                    Transform(buffer_);
                    bufferSize_ = 0u;
                }
                while (bufferSize_ < 56u) {
                    buffer_[bufferSize_++] = 0u;
                }
                for (unsigned int index = 0u; index < 8u; ++index) {
                    buffer_[56u + index] = static_cast<std::uint8_t>(
                        bitCount_ >> (56u - index * 8u));
                }
                Transform(buffer_);

                std::array<std::uint8_t, 32> output{};
                for (unsigned int word = 0u; word < state_.size(); ++word) {
                    for (unsigned int byte = 0u; byte < 4u; ++byte) {
                        output[word * 4u + byte] = static_cast<std::uint8_t>(
                            state_[word] >> (24u - byte * 8u));
                    }
                }
                return output;
            }

        private:
            void Transform(const std::array<std::uint8_t, 64>& block) noexcept
            {
                std::array<std::uint32_t, 64> schedule{};
                for (unsigned int index = 0u; index < 16u; ++index) {
                    schedule[index] =
                        (static_cast<std::uint32_t>(block[index * 4u]) << 24u) |
                        (static_cast<std::uint32_t>(block[index * 4u + 1u]) << 16u) |
                        (static_cast<std::uint32_t>(block[index * 4u + 2u]) << 8u) |
                        static_cast<std::uint32_t>(block[index * 4u + 3u]);
                }
                for (unsigned int index = 16u; index < schedule.size(); ++index) {
                    schedule[index] = Gamma1(schedule[index - 2u]) +
                        schedule[index - 7u] + Gamma0(schedule[index - 15u]) +
                        schedule[index - 16u];
                }

                auto a = state_[0];
                auto b = state_[1];
                auto c = state_[2];
                auto d = state_[3];
                auto e = state_[4];
                auto f = state_[5];
                auto g = state_[6];
                auto h = state_[7];
                for (unsigned int index = 0u; index < schedule.size(); ++index) {
                    const auto temp1 = h + Sigma1(e) + Ch(e, f, g) +
                        kRoundConstants[index] + schedule[index];
                    const auto temp2 = Sigma0(a) + Maj(a, b, c);
                    h = g;
                    g = f;
                    f = e;
                    e = d + temp1;
                    d = c;
                    c = b;
                    b = a;
                    a = temp1 + temp2;
                }
                state_[0] += a;
                state_[1] += b;
                state_[2] += c;
                state_[3] += d;
                state_[4] += e;
                state_[5] += f;
                state_[6] += g;
                state_[7] += h;
            }

            std::array<std::uint32_t, 8> state_{};
            std::array<std::uint8_t, 64> buffer_{};
            std::size_t bufferSize_{};
            std::uint64_t bitCount_{};
        };

        bool IsHexDigest(std::string_view digest)
        {
            if (digest.size() != 64u) {
                return false;
            }
            return std::ranges::all_of(digest, [](const char value) {
                return std::isxdigit(static_cast<unsigned char>(value)) != 0;
            });
        }

        bool IsFiniteFloatBits(std::uint32_t bits)
        {
            return std::isfinite(std::bit_cast<float>(bits));
        }

        void AppendU32(std::string& output, std::uint32_t value)
        {
            output.append(reinterpret_cast<const char*>(&value), sizeof(value));
        }

        void AppendU64(std::string& output, std::uint64_t value)
        {
            output.append(reinterpret_cast<const char*>(&value), sizeof(value));
        }

        void AppendI32(std::string& output, std::int32_t value)
        {
            output.append(reinterpret_cast<const char*>(&value), sizeof(value));
        }

        void AppendI64(std::string& output, std::int64_t value)
        {
            output.append(reinterpret_cast<const char*>(&value), sizeof(value));
        }

        void AppendBool(std::string& output, bool value)
        {
            output.push_back(value ? '\x01' : '\x00');
        }

        void AppendString(std::string& output, std::string_view value)
        {
            AppendU64(output, value.size());
            output.append(value);
        }

        void AppendArray(std::string& output, const ArraySummary& value)
        {
            AppendU32(output, value.count);
            AppendU32(output, value.capacity);
            AppendString(output, value.digest);
        }

        void AppendTransforms(
            std::string& output,
            const std::vector<TransformSummary>& values)
        {
            AppendU64(output, values.size());
            for (const auto& value : values) {
                for (const auto bits : value.translation) {
                    AppendU32(output, bits);
                }
                for (const auto bits : value.rotation) {
                    AppendU32(output, bits);
                }
                for (const auto bits : value.scale) {
                    AppendU32(output, bits);
                }
            }
        }

        void AppendChunks(
            std::string& output,
            const std::vector<ChunkSummary>& values)
        {
            AppendU64(output, values.size());
            for (const auto& value : values) {
                output.append(reinterpret_cast<const char*>(&value.transformIndex), sizeof(value.transformIndex));
                AppendU32(output, value.materialInfo);
            }
        }

        void AppendVtableTargets(
            std::string& output,
            const std::vector<VtableTargetSummary>& values)
        {
            AppendU64(output, values.size());
            for (const auto& value : values) {
                AppendU64(output, value.rva);
                AppendString(output, value.classification);
            }
        }

        void AppendCodeRanges(
            std::string& output,
            const std::vector<CodeRangeSummary>& values)
        {
            AppendU64(output, values.size());
            for (const auto& value : values) {
                AppendString(output, value.role);
                AppendU64(output, value.targetRva);
                AppendU64(output, value.beginRva);
                AppendU64(output, value.endRva);
                AppendU32(output, value.size);
                AppendString(output, value.digest);
                AppendBool(output, value.rawDumpWritten);
            }
        }

        void AppendRttiBases(
            std::string& output,
            const std::vector<RttiBaseSummary>& values)
        {
            AppendU64(output, values.size());
            for (const auto& value : values) {
                AppendString(output, value.typeName);
                AppendI32(output, value.mdisp);
                AppendI32(output, value.pdisp);
                AppendI32(output, value.vdisp);
                AppendU32(output, value.attributes);
            }
        }

        void AppendJsonString(std::string& output, std::string_view value)
        {
            output.push_back('"');
            for (const auto character : value) {
                switch (character) {
                case '\\': output.append("\\\\"); break;
                case '"': output.append("\\\""); break;
                case '\n': output.append("\\n"); break;
                case '\r': output.append("\\r"); break;
                case '\t': output.append("\\t"); break;
                default:
                    if (static_cast<unsigned char>(character) < 0x20u) {
                        output.append("\\u00");
                        constexpr char digits[] = "0123456789abcdef";
                        output.push_back(digits[(static_cast<unsigned char>(character) >> 4u) & 0x0Fu]);
                        output.push_back(digits[static_cast<unsigned char>(character) & 0x0Fu]);
                    } else {
                        output.push_back(character);
                    }
                    break;
                }
            }
            output.push_back('"');
        }

        void AppendJsonBool(std::string& output, bool value)
        {
            output.append(value ? "true" : "false");
        }

        void AppendJsonArraySummary(
            std::string& output,
            const char* name,
            const ArraySummary& value)
        {
            output.push_back('"');
            output.append(name);
            output.append("\":{\"count\":");
            output.append(std::to_string(value.count));
            output.append(",\"capacity\":");
            output.append(std::to_string(value.capacity));
            output.append(",\"digest\":");
            AppendJsonString(output, value.digest);
            output.push_back('}');
        }

        template <std::size_t Size>
        void AppendJsonBits(
            std::string& output,
            const std::array<std::uint32_t, Size>& bits)
        {
            output.push_back('[');
            for (std::size_t index = 0u; index < bits.size(); ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                output.append(std::to_string(bits[index]));
            }
            output.push_back(']');
        }

        template <std::size_t Size>
        void AppendJsonU64(
            std::string& output,
            const std::array<std::uint64_t, Size>& values)
        {
            output.push_back('[');
            for (std::size_t index = 0u; index < values.size(); ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                output.append(std::to_string(values[index]));
            }
            output.push_back(']');
        }

        template <std::size_t Size>
        void AppendJsonU8(
            std::string& output,
            const std::array<std::uint8_t, Size>& values)
        {
            output.push_back('[');
            for (std::size_t index = 0u; index < values.size(); ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                output.append(std::to_string(values[index]));
            }
            output.push_back(']');
        }

        void AppendJsonVtableTargets(
            std::string& output,
            const std::vector<VtableTargetSummary>& values)
        {
            output.push_back('[');
            for (std::size_t index = 0u; index < values.size(); ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                output.append("{\"rva\":");
                output.append(std::to_string(values[index].rva));
                output.append(",\"classification\":");
                AppendJsonString(output, values[index].classification);
                output.push_back('}');
            }
            output.push_back(']');
        }

        void AppendJsonRttiBases(
            std::string& output,
            const std::vector<RttiBaseSummary>& values)
        {
            output.push_back('[');
            for (std::size_t index = 0u; index < values.size(); ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                const auto& value = values[index];
                output.append("{\"type_name\":");
                AppendJsonString(output, value.typeName);
                output.append(",\"mdisp\":");
                output.append(std::to_string(value.mdisp));
                output.append(",\"pdisp\":");
                output.append(std::to_string(value.pdisp));
                output.append(",\"vdisp\":");
                output.append(std::to_string(value.vdisp));
                output.append(",\"attributes\":");
                output.append(std::to_string(value.attributes));
                output.push_back('}');
            }
            output.push_back(']');
        }

        void AppendJsonCodeRanges(
            std::string& output,
            const std::vector<CodeRangeSummary>& values)
        {
            output.push_back('[');
            for (std::size_t index = 0u; index < values.size(); ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                const auto& value = values[index];
                output.append("{\"role\":");
                AppendJsonString(output, value.role);
                output.append(",\"target_rva\":");
                output.append(std::to_string(value.targetRva));
                output.append(",\"begin_rva\":");
                output.append(std::to_string(value.beginRva));
                output.append(",\"end_rva\":");
                output.append(std::to_string(value.endRva));
                output.append(",\"size\":");
                output.append(std::to_string(value.size));
                output.append(",\"digest\":");
                AppendJsonString(output, value.digest);
                output.append(",\"raw_dump_written\":");
                AppendJsonBool(output, value.rawDumpWritten);
                output.push_back('}');
            }
            output.push_back(']');
        }
    }

    ModelPathResult NormalizeModelPath(std::string_view path)
    {
        ModelPathResult result{};
        if (path.empty()) {
            result.error = "collision model path is empty";
            return result;
        }
        if (path.size() > kMaximumModelPathBytes) {
            result.error = "collision model path exceeds bounded length";
            return result;
        }

        std::string normalized;
        normalized.reserve(path.size());
        std::size_t componentStart = 0u;
        for (std::size_t index = 0u; index < path.size(); ++index) {
            const auto character = static_cast<unsigned char>(path[index]);
            if (character < 0x20u || character == 0x7Fu || character == 0u) {
                result.error = "collision model path contains a control byte";
                return result;
            }
            if (path[index] == '\\' || path[index] == '/') {
                if (index == 0u || index + 1u == path.size() ||
                    (index > 0u && (path[index - 1u] == '/' ||
                                    path[index - 1u] == '\\'))) {
                    result.error = "collision model path has an empty component";
                    return result;
                }
                const auto component = path.substr(componentStart, index - componentStart);
                if (component == "." || component == "..") {
                    result.error = "collision model path contains traversal";
                    return result;
                }
                normalized.push_back('/');
                componentStart = index + 1u;
                continue;
            }
            if (index == 0u &&
                (path[index] == ':' || path[index] == '~')) {
                result.error = "collision model path is not relative";
                return result;
            }
            if (path[index] == ':') {
                result.error = "collision model path contains a drive separator";
                return result;
            }
            normalized.push_back(static_cast<char>(std::tolower(character)));
        }
        const auto finalComponent = path.substr(componentStart);
        if (finalComponent == "." || finalComponent == "..") {
            result.error = "collision model path contains traversal";
            return result;
        }
        if (normalized.size() < 11u ||
            normalized.compare(0u, 7u, "meshes/") != 0 ||
            normalized.substr(normalized.size() - 4u) != ".nif") {
            result.error = "collision model path must be a relative meshes NIF";
            return result;
        }
        result.valid = true;
        result.normalized = std::move(normalized);
        return result;
    }

    ModuleRvaResult NormalizeModuleRva(
        std::uintptr_t moduleBase,
        std::uintptr_t moduleEnd,
        std::uintptr_t address)
    {
        ModuleRvaResult result{};
        if (moduleBase == 0u || moduleEnd <= moduleBase) {
            result.error = "module range is invalid";
            return result;
        }
        if (address < moduleBase || address >= moduleEnd) {
            result.error = "address is outside the audited module";
            return result;
        }
        result.valid = true;
        result.rva = static_cast<std::uint64_t>(address - moduleBase);
        return result;
    }

    bool IsWholeRangeInSegment(
        std::uintptr_t begin,
        std::uintptr_t end,
        std::uintptr_t segmentBegin,
        std::uintptr_t segmentEnd)
    {
        return begin < end && segmentBegin < segmentEnd &&
            begin >= segmentBegin && end <= segmentEnd;
    }

    bool IsAggregateWithinLimit(
        std::size_t aggregate,
        std::size_t addition,
        std::size_t limit)
    {
        return aggregate <= limit && addition <= limit - aggregate;
    }

    MoppVtableMatch MatchMoppVtableRva(
        std::uint64_t observedRva,
        std::span<const MoppVtableCandidate> candidates)
    {
        MoppVtableMatch result{};
        for (const auto& candidate : candidates) {
            if (candidate.rva != 0u && candidate.rva == observedRva) {
                ++result.matchCount;
                if (result.matchCount == 1u) {
                    result.name = candidate.name;
                    result.addressLibraryId = candidate.addressLibraryId;
                }
            }
        }
        result.kind = result.matchCount == 0u ? MoppVtableMatchKind::none :
            result.matchCount == 1u ? MoppVtableMatchKind::unique :
                                       MoppVtableMatchKind::ambiguous;
        if (result.kind != MoppVtableMatchKind::unique) {
            result.name = {};
            result.addressLibraryId = 0u;
        }
        return result;
    }

    MsvcRttiHeaderValidationResult ValidateMsvcRttiHeaders(
        std::uint32_t locatorSignature,
        std::uint32_t locatorSelfRva,
        std::uint64_t locatorRva,
        std::uint32_t hierarchySignature)
    {
        MsvcRttiHeaderValidationResult result{};
        if (locatorSignature != 1u) {
            result.error = "MSVC RTTI locator signature is not x64 signature 1";
            return result;
        }
        if (locatorRva > std::numeric_limits<std::uint32_t>::max()) {
            result.error = "MSVC RTTI locator RVA exceeds 32-bit width";
            return result;
        }
        if (locatorSelfRva != static_cast<std::uint32_t>(locatorRva)) {
            result.error = "MSVC RTTI locator self RVA disagrees";
            return result;
        }
        if (hierarchySignature != 0u) {
            result.error = "MSVC RTTI class hierarchy signature is unsupported";
            return result;
        }
        result.valid = true;
        return result;
    }

    bool IsTerminatedVtablePrefix(
        std::size_t capturedCount,
        bool terminationObserved,
        std::size_t maximumCount)
    {
        return maximumCount != 0u && capturedCount != 0u &&
            capturedCount <= maximumCount && terminationObserved;
    }

    CaptureValidationResult ValidateCapture(const CaptureRecord& capture)
    {
        CaptureValidationResult result{};
        const auto path = NormalizeModelPath(capture.modelPath);
        if (!path.valid) {
            result.error = path.error;
            return result;
        }
        if (capture.status != CaptureStatus::ready) {
            result.error = "capture status is not ready";
            return result;
        }
        if (capture.demandError != 0u || !capture.rootPresent ||
            !capture.rootParentNull || !capture.rootUserDataNull) {
            result.error = "capture lacks successful unattached root evidence";
            return result;
        }
        if (capture.sceneObjectCount == 0u ||
            capture.sceneObjectCount > kMaximumSceneObjects ||
            capture.maximumDepth > kMaximumSceneDepth ||
            capture.collisionOwnerCount == 0u ||
            capture.collisionOwnerCount > capture.sceneObjectCount) {
            result.error = "capture scene counts exceed bounds";
            return result;
        }
        if (capture.collisionObjectType.empty() || capture.bodyType.empty() ||
            capture.nativeRigidType.empty() ||
            capture.nativeRootShapeType.empty() ||
            !capture.collisionSceneObjectMatches ||
            !capture.collisionOwnerTransformsPresent ||
            !capture.nativeRigidMotionTransformPresent ||
            !capture.nativeRigidMotionQuaternionsPresent ||
            !std::ranges::all_of(
                capture.collisionOwnerLocalRotationBits,
                IsFiniteFloatBits) ||
            !std::ranges::all_of(
                capture.collisionOwnerLocalTranslationBits,
                IsFiniteFloatBits) ||
            !IsFiniteFloatBits(capture.collisionOwnerLocalScaleBits) ||
            std::bit_cast<float>(capture.collisionOwnerLocalScaleBits) == 0.0F ||
            !std::ranges::all_of(
                capture.collisionOwnerWorldRotationBits,
                IsFiniteFloatBits) ||
            !std::ranges::all_of(
                capture.collisionOwnerWorldTranslationBits,
                IsFiniteFloatBits) ||
            !IsFiniteFloatBits(capture.collisionOwnerWorldScaleBits) ||
            std::bit_cast<float>(capture.collisionOwnerWorldScaleBits) == 0.0F ||
            !std::ranges::all_of(
                capture.nativeRigidMotionRotationBits,
                IsFiniteFloatBits) ||
            !std::ranges::all_of(
                capture.nativeRigidMotionTranslationBits,
                IsFiniteFloatBits) ||
            !std::ranges::all_of(
                capture.nativeRigidMotionQuaternion0Bits,
                IsFiniteFloatBits) ||
            !std::ranges::all_of(
                capture.nativeRigidMotionQuaternion1Bits,
                IsFiniteFloatBits) ||
            std::ranges::all_of(
                capture.nativeRigidMotionQuaternion0Bits,
                [](std::uint32_t bits) {
                    return (bits & 0x7FFFFFFFu) == 0u;
                }) ||
            std::ranges::all_of(
                capture.nativeRigidMotionQuaternion1Bits,
                [](std::uint32_t bits) {
                    return (bits & 0x7FFFFFFFu) == 0u;
                }) ||
            !capture.bodyWorldNull ||
            !capture.nativeRigidVtableMatched ||
            !capture.nativeRootShapePresent) {
            result.error = "capture lacks a complete typed unattached chain";
            return result;
        }
        if (capture.nativeRootShapeVtableModule.empty() ||
            capture.nativeRootShapeVtableRva == 0u ||
            capture.nativeRootShapeVtableMatch.empty() ||
            capture.nativeRootShapeVtableAddressLibraryId == 0u ||
            capture.nativeRootShapeVtableTargets.empty() ||
            capture.nativeRootShapeVtableTargets.size() >
                kMaximumShapeVtableTargets ||
            !IsHexDigest(capture.nativeRootShapeVtableDigest) ||
            capture.nativeRootShapeRttiType.empty() ||
            capture.nativeRootShapeRttiBases.empty() ||
            capture.nativeRootShapeRttiBases.size() > kMaximumShapeRttiBases) {
            result.error = "capture lacks bounded native shape identity evidence";
            return result;
        }
        const bool traceDiscriminator =
            capture.nativeRigidMotionSetRotationTraceDiscriminatorPresent;
        const bool m00Discriminator =
            capture.nativeRigidMotionSetRotationM00DiscriminatorPresent;
        const bool branchTriad =
            capture.nativeRigidMotionSetRotationBranchTriadPresent;
        const auto branchTriadFieldsAreZero = [&capture]() {
            return capture.nativeRigidMotionSetRotationBranchTriadRole.empty() &&
                capture.nativeRigidMotionSetRotationBranchTriadBranch.empty() &&
                capture.nativeRigidMotionSetRotationBranchTriadObservationKind.empty() &&
                std::ranges::all_of(
                    capture.nativeRigidMotionSetRotationBranchTriadMatrixBits,
                    [](std::uint32_t value) { return value == 0u; });
        };
        if ((traceDiscriminator && m00Discriminator) ||
            (branchTriad && (traceDiscriminator || m00Discriminator))) {
            result.error = "SetRotation discriminator modes overlap";
            return result;
        }
        if (traceDiscriminator &&
            (path.normalized != kControlledTraceFixturePath ||
             capture.nativeRigidMotionSetRotationTraceDiscriminatorObservationKind !=
                 "verified-trace-positive-owner-rotation" ||
             capture.collisionOwnerWorldRotationBits !=
                 kControlledTraceOwnerWorldRotationBits)) {
            result.error = "controlled trace discriminator evidence is malformed";
            return result;
        }
        if (m00Discriminator &&
            (path.normalized != kCapsulePine05FixturePath ||
             capture.nativeRigidMotionSetRotationM00DiscriminatorObservationKind !=
                 kControlledM00ObservationKind ||
             capture.collisionOwnerWorldRotationBits !=
                 kControlledM00OwnerWorldRotationBits)) {
            result.error = "controlled m00 discriminator evidence is malformed";
            return result;
        }
        if (branchTriad) {
            const auto& branch =
                capture.nativeRigidMotionSetRotationBranchTriadBranch;
            const auto expectedMarker =
                branch == "m00" ?
                    "verified-schema25-largest-diagonal-m00-owner-rotation" :
                branch == "m11" ?
                    "verified-schema25-largest-diagonal-m11-owner-rotation" :
                branch == "m22" ?
                    "verified-schema25-largest-diagonal-m22-owner-rotation" :
                    "";
            const auto* expectedMatrix =
                branch == "m00" ? &kControlledBranchTriadM00OwnerWorldRotationBits :
                branch == "m11" ? &kControlledBranchTriadM11OwnerWorldRotationBits :
                branch == "m22" ? &kControlledBranchTriadM22OwnerWorldRotationBits :
                    nullptr;
            const auto branchRolePrefix =
                "20260826-schema25-" + branch + "-run-";
            const bool roleValid =
                branch.empty() ?
                    capture.nativeRigidMotionSetRotationBranchTriadRole ==
                        "20260826-schema25-pine05-control-01" :
                    expectedMatrix != nullptr &&
                    (capture.nativeRigidMotionSetRotationBranchTriadRole ==
                         branchRolePrefix + "01" ||
                     capture.nativeRigidMotionSetRotationBranchTriadRole ==
                         branchRolePrefix + "02" ||
                     capture.nativeRigidMotionSetRotationBranchTriadRole ==
                         branchRolePrefix + "03");
            if (branch.empty()) {
                if (!roleValid ||
                    capture.nativeRigidMotionSetRotationBranchTriadObservationKind.empty() == false ||
                    std::ranges::any_of(
                        capture.nativeRigidMotionSetRotationBranchTriadMatrixBits,
                        [](std::uint32_t value) { return value != 0u; }) ||
                    capture.nativeRigidMotionSetRotationExperimentPresent) {
                    result.error = "schema25 control evidence is malformed";
                    return result;
                }
            } else if (!roleValid || expectedMatrix == nullptr ||
                       path.normalized != kCapsulePine05FixturePath ||
                       capture.nativeRigidMotionSetRotationBranchTriadObservationKind !=
                           expectedMarker ||
                       capture.nativeRigidMotionSetRotationBranchTriadMatrixBits !=
                           *expectedMatrix ||
                       capture.collisionOwnerWorldRotationBits != *expectedMatrix) {
                result.error = "schema25 branch-triad evidence is malformed";
                return result;
            }
        } else if (!branchTriadFieldsAreZero()) {
            result.error = "unpopulated schema25 branch-triad fields are nonzero";
            return result;
        }
        if (!traceDiscriminator &&
            !capture.nativeRigidMotionSetRotationTraceDiscriminatorObservationKind.empty()) {
            result.error = "unpopulated trace discriminator fields are nonzero";
            return result;
        }
        if (!m00Discriminator &&
            !capture.nativeRigidMotionSetRotationM00DiscriminatorObservationKind.empty()) {
            result.error = "unpopulated m00 discriminator fields are nonzero";
            return result;
        }
        const bool rotationResetRequired =
            path.normalized == kCapsulePine04FixturePath || traceDiscriminator ||
            m00Discriminator || (branchTriad &&
                !capture.nativeRigidMotionSetRotationBranchTriadBranch.empty());
        const auto finiteResetBits = [&capture]() {
            return std::ranges::all_of(
                       capture.nativeRigidMotionIdentityResetRotationBits,
                       IsFiniteFloatBits) &&
                   std::ranges::all_of(
                       capture.nativeRigidMotionIdentityResetQuaternion0Bits,
                       IsFiniteFloatBits) &&
                   std::ranges::all_of(
                       capture.nativeRigidMotionIdentityResetQuaternion1Bits,
                       IsFiniteFloatBits) &&
                   std::ranges::all_of(
                       capture.nativeRigidMotionRestoredRotationBits,
                       IsFiniteFloatBits) &&
                   std::ranges::all_of(
                       capture.nativeRigidMotionRestoredQuaternion0Bits,
                       IsFiniteFloatBits) &&
                   std::ranges::all_of(
                       capture.nativeRigidMotionRestoredQuaternion1Bits,
                       IsFiniteFloatBits);
        };
        const auto resetBitsAreZero = [&capture]() {
            const auto allZero = [](const auto& values) {
                return std::ranges::all_of(
                    values, [](std::uint32_t value) { return value == 0u; });
            };
            return allZero(
                       capture.nativeRigidMotionIdentityResetRotationBits) &&
                   allZero(
                       capture.nativeRigidMotionIdentityResetQuaternion0Bits) &&
                   allZero(
                       capture.nativeRigidMotionIdentityResetQuaternion1Bits) &&
                   allZero(capture.nativeRigidMotionRestoredRotationBits) &&
                   allZero(
                       capture.nativeRigidMotionRestoredQuaternion0Bits) &&
                   allZero(
                       capture.nativeRigidMotionRestoredQuaternion1Bits);
        };
        constexpr std::array<std::uint32_t, 9> kIdentityMatrixBits{
            0x3F800000u, 0u, 0u,
            0u, 0x3F800000u, 0u,
            0u, 0u, 0x3F800000u };
        constexpr std::array<std::uint32_t, 4> kIdentityQuaternionBits{
            0u, 0u, 0u, 0x3F800000u };
        if (capture.nativeRigidMotionRotationResetPresent !=
                rotationResetRequired ||
            (rotationResetRequired &&
             (!finiteResetBits() ||
              capture.nativeRigidMotionIdentityResetRotationBits !=
                  kIdentityMatrixBits ||
              capture.nativeRigidMotionIdentityResetQuaternion0Bits !=
                  kIdentityQuaternionBits ||
              capture.nativeRigidMotionIdentityResetQuaternion1Bits !=
                  kIdentityQuaternionBits ||
              capture.nativeRigidMotionRestoredQuaternion0Bits !=
                  capture.nativeRigidMotionQuaternion0Bits ||
              capture.nativeRigidMotionRestoredQuaternion1Bits !=
                  capture.nativeRigidMotionQuaternion0Bits)) ||
            (!rotationResetRequired && !resetBitsAreZero())) {
            result.error = "capture lacks the bounded pine04 rotation reset";
            return result;
        }
        const auto experimentArraysAreZero = [&capture]() {
            return capture.nativeRigidMotionSetRotationExperimentSampleCount ==
                       0u &&
                   std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationExperimentInputQuaternionBits,
                       [](std::uint32_t value) { return value == 0u; }) &&
                   std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationExperimentOutputMatrixBits,
                       [](std::uint32_t value) { return value == 0u; }) &&
                   std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationExperimentOutputTranslationBits,
                       [](std::uint32_t value) { return value == 0u; }) &&
                   std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationExperimentOriginalMatrixBits,
                       [](std::uint32_t value) { return value == 0u; }) &&
                   std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationExperimentRestoredMatrixBits,
                   [](std::uint32_t value) { return value == 0u; });
        };
        const auto rangeNonaliasFieldsAreZero = [&capture]() {
            return capture.nativeRigidMotionSetRotationRangeNonaliasObservationKind.empty() &&
                capture.nativeRigidMotionSetRotationRangeNonaliasSampleCount == 0u &&
                capture.nativeRigidMotionSetRotationRangeNonaliasSourceRangeBytes == 0u &&
                capture.nativeRigidMotionSetRotationRangeNonaliasDestinationRangeBytes == 0u &&
                capture.nativeRigidMotionSetRotationRangeNonaliasPreAcceptedCount == 0u &&
                capture.nativeRigidMotionSetRotationRangeNonaliasPostAcceptedCount == 0u &&
                capture.nativeRigidMotionSetRotationRangeNonaliasOverlapRejectCount == 0u &&
                capture.nativeRigidMotionSetRotationRangeNonaliasOverflowRejectCount == 0u &&
                capture.nativeRigidMotionSetRotationRangeNonaliasRefusalCount == 0u;
        };
        if (!capture.nativeRigidMotionSetRotationExperimentPresent) {
            if (traceDiscriminator || m00Discriminator ||
                (branchTriad &&
                 !capture.nativeRigidMotionSetRotationBranchTriadBranch.empty()) ||
                !capture.nativeRigidMotionSetRotationExperimentObservationKind.empty() ||
                !experimentArraysAreZero() ||
                capture.nativeRigidMotionSetRotationRangeNonaliasPresent ||
                !rangeNonaliasFieldsAreZero()) {
                result.error =
                    "unpopulated SetRotation experiment fields are nonzero";
                return result;
            }
        } else {
            const auto expectedInput =
                kSetRotationExperimentInputQuaternionBits;
            const auto finiteOutput = std::ranges::all_of(
                capture.nativeRigidMotionSetRotationExperimentOutputMatrixBits,
                IsFiniteFloatBits);
            const auto finiteTranslation = std::ranges::all_of(
                capture.nativeRigidMotionSetRotationExperimentOutputTranslationBits,
                IsFiniteFloatBits);
            const auto finiteRestoration =
                std::ranges::all_of(
                    capture.nativeRigidMotionSetRotationExperimentOriginalMatrixBits,
                    IsFiniteFloatBits) &&
                std::ranges::all_of(
                    capture.nativeRigidMotionSetRotationExperimentRestoredMatrixBits,
                    IsFiniteFloatBits);
            bool translationStable = true;
            for (std::size_t sample = 0u;
                 sample < kSetRotationExperimentSampleCount;
                 ++sample) {
                for (std::size_t lane = 0u; lane < 3u; ++lane) {
                    translationStable = translationStable &&
                        capture.nativeRigidMotionSetRotationExperimentOutputTranslationBits[
                            sample * 3u + lane] ==
                        capture.nativeRigidMotionTranslationBits[lane];
                }
            }
            bool originalRotationMatches = true;
            for (std::size_t column = 0u;
                 column < 3u;
                 ++column) {
                for (std::size_t lane = 0u; lane < 3u; ++lane) {
                    originalRotationMatches = originalRotationMatches &&
                        capture.nativeRigidMotionSetRotationExperimentOriginalMatrixBits[
                            column * 4u + lane] ==
                        capture.nativeRigidMotionRotationBits[column * 3u + lane];
                }
            }
            if (!rotationResetRequired ||
                capture.nativeRigidMotionSetRotationExperimentObservationKind !=
                    "verified-set-rotation-output" ||
                capture.nativeRigidMotionSetRotationExperimentSampleCount !=
                    kSetRotationExperimentSampleCount ||
                capture.nativeRigidMotionSetRotationExperimentInputQuaternionBits !=
                    expectedInput ||
                !finiteOutput || !finiteTranslation || !finiteRestoration ||
                !translationStable ||
                !originalRotationMatches ||
                capture.nativeRigidMotionSetRotationExperimentRestoredMatrixBits !=
                    capture.nativeRigidMotionSetRotationExperimentOriginalMatrixBits ||
                capture.nativeRigidMotionRestoredRotationBits !=
                    capture.nativeRigidMotionRotationBits) {
                result.error =
                    "SetRotation experiment corpus or restoration is malformed";
                return result;
            }
            if (!capture.nativeRigidMotionSetRotationRangeNonaliasPresent ||
                capture.nativeRigidMotionSetRotationRangeNonaliasObservationKind !=
                    kSetRotationRangeNonaliasObservationKind ||
                capture.nativeRigidMotionSetRotationRangeNonaliasSampleCount !=
                    kSetRotationExperimentSampleCount ||
                capture.nativeRigidMotionSetRotationRangeNonaliasSourceRangeBytes !=
                    kSetRotationSourceRangeBytes ||
                capture.nativeRigidMotionSetRotationRangeNonaliasDestinationRangeBytes !=
                    kSetRotationDestinationRangeBytes ||
                capture.nativeRigidMotionSetRotationRangeNonaliasPreAcceptedCount !=
                    kSetRotationExperimentSampleCount ||
                capture.nativeRigidMotionSetRotationRangeNonaliasPostAcceptedCount !=
                    kSetRotationExperimentSampleCount ||
                capture.nativeRigidMotionSetRotationRangeNonaliasOverlapRejectCount != 0u ||
                capture.nativeRigidMotionSetRotationRangeNonaliasOverflowRejectCount != 0u ||
                capture.nativeRigidMotionSetRotationRangeNonaliasRefusalCount != 0u) {
                result.error = "SetRotation source/destination range evidence is malformed";
                return result;
            }
        }
        const auto constantEvidenceArraysAreZero = [&capture]() {
            return std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationConstantOperandRvas,
                       [](std::uint64_t value) { return value == 0u; }) &&
                std::ranges::all_of(
                    capture.nativeRigidMotionSetRotationConstantOperandDigests,
                    [](const std::string& value) { return value.empty(); }) &&
                std::ranges::all_of(
                    capture.nativeRigidMotionSetRotationConstantOperandBits,
                    [](std::uint32_t value) { return value == 0u; });
        };
        const auto mxcsrEvidenceArraysAreZero = [&capture]() {
            return std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationMxcsrBoundaryPre,
                       [](std::uint32_t value) { return value == 0u; }) &&
                std::ranges::all_of(
                    capture.nativeRigidMotionSetRotationMxcsrBoundaryPost,
                    [](std::uint32_t value) { return value == 0u; }) &&
                std::ranges::all_of(
                    capture.nativeRigidMotionSetRotationMxcsrIdentityResetPre,
                    [](std::uint32_t value) { return value == 0u; }) &&
                std::ranges::all_of(
                    capture.nativeRigidMotionSetRotationMxcsrIdentityResetPost,
                    [](std::uint32_t value) { return value == 0u; }) &&
                std::ranges::all_of(
                    capture.nativeRigidMotionSetRotationMxcsrSamplePre,
                    [](std::uint32_t value) { return value == 0u; }) &&
                std::ranges::all_of(
                    capture.nativeRigidMotionSetRotationMxcsrSamplePost,
                    [](std::uint32_t value) { return value == 0u; });
        };
        const bool constantOperandsPresent =
            capture.nativeRigidMotionSetRotationConstantOperandsPresent;
        const bool mxcsrPresent =
            capture.nativeRigidMotionSetRotationMxcsrPresent;
        if (!constantOperandsPresent) {
            if (!capture.nativeRigidMotionSetRotationConstantOperandsObservationKind.empty() ||
                !capture.nativeRigidMotionSetRotationConstantOperandsSectionKind.empty() ||
                !constantEvidenceArraysAreZero()) {
                result.error = "unpopulated SetRotation constant fields are nonzero";
                return result;
            }
        }
        if (!mxcsrPresent) {
            if (!capture.nativeRigidMotionSetRotationMxcsrObservationKind.empty() ||
                !mxcsrEvidenceArraysAreZero()) {
                result.error = "unpopulated SetRotation MXCSR fields are nonzero";
                return result;
            }
        }
        if (constantOperandsPresent || mxcsrPresent) {
            const auto lowerDigest = [](std::string_view digest) {
                return digest.size() == 64u && std::ranges::all_of(
                    digest,
                    [](char value) {
                        return (value >= '0' && value <= '9') ||
                            (value >= 'a' && value <= 'f');
                    });
            };
            if (capture.status != CaptureStatus::ready ||
                !rotationResetRequired ||
                !capture.nativeRigidMotionSetRotationExperimentPresent ||
                !constantOperandsPresent || !mxcsrPresent ||
                capture.nativeRigidMotionSetRotationConstantOperandsObservationKind !=
                    "verified-set-rotation-constant-operands" ||
                capture.nativeRigidMotionSetRotationConstantOperandsSectionKind !=
                    "rdata-readonly-image" ||
                capture.nativeRigidMotionSetRotationMxcsrObservationKind !=
                    "verified-set-rotation-mxcsr-owner-thread" ||
                capture.nativeRigidMotionSetRotationConstantOperandRvas !=
                    kSetRotationConstantOperandRvas) {
                result.error = "SetRotation constant/MXCSR evidence is malformed";
                return result;
            }
            for (std::size_t operand = 0u;
                 operand < kSetRotationConstantOperandCount;
                 ++operand) {
                if (!lowerDigest(
                        capture.nativeRigidMotionSetRotationConstantOperandDigests[
                            operand])) {
                    result.error = "SetRotation constant digest is not lowercase SHA-256";
                    return result;
                }
                const auto* words =
                    capture.nativeRigidMotionSetRotationConstantOperandBits.data() +
                    operand * kSetRotationConstantOperandWordCount;
                std::array<std::byte, 16u> bytes{};
                std::memcpy(bytes.data(), words, bytes.size());
                if (Sha256Hex(std::span<const std::byte>(bytes.data(), bytes.size())) !=
                    capture.nativeRigidMotionSetRotationConstantOperandDigests[operand]) {
                    result.error = "SetRotation constant digest does not bind words";
                    return result;
                }
            }
            const auto validMxcsr = [](std::uint32_t value) {
                return (value & 0xFFFF0000u) == 0u;
            };
            const auto stablePair = [validMxcsr](std::uint32_t pre,
                                                  std::uint32_t post) {
                return validMxcsr(pre) && validMxcsr(post) && pre == post;
            };
            for (std::size_t index = 0u;
                 index < kSetRotationMxcsrBoundaryCount;
                 ++index) {
                if (!stablePair(
                        capture.nativeRigidMotionSetRotationMxcsrBoundaryPre[index],
                        capture.nativeRigidMotionSetRotationMxcsrBoundaryPost[index])) {
                    result.error = "SetRotation boundary MXCSR changed or is invalid";
                    return result;
                }
            }
            for (std::size_t index = 0u;
                 index < kSetRotationExperimentSampleCount;
                 ++index) {
                if (!stablePair(
                        capture.nativeRigidMotionSetRotationMxcsrIdentityResetPre[index],
                        capture.nativeRigidMotionSetRotationMxcsrIdentityResetPost[index]) ||
                    !stablePair(
                        capture.nativeRigidMotionSetRotationMxcsrSamplePre[index],
                        capture.nativeRigidMotionSetRotationMxcsrSamplePost[index])) {
                    result.error = "SetRotation sample MXCSR changed or is invalid";
                    return result;
                }
            }
            const auto expectedMxcsr =
                capture.nativeRigidMotionSetRotationMxcsrBoundaryPre[0];
            const auto allMxcsrValues = [&](const auto& values) {
                return std::ranges::all_of(
                    values,
                    [expectedMxcsr](std::uint32_t value) {
                        return value == expectedMxcsr;
                    });
            };
            if (!allMxcsrValues(capture.nativeRigidMotionSetRotationMxcsrBoundaryPre) ||
                !allMxcsrValues(capture.nativeRigidMotionSetRotationMxcsrBoundaryPost) ||
                !allMxcsrValues(capture.nativeRigidMotionSetRotationMxcsrIdentityResetPre) ||
                !allMxcsrValues(capture.nativeRigidMotionSetRotationMxcsrIdentityResetPost) ||
                !allMxcsrValues(capture.nativeRigidMotionSetRotationMxcsrSamplePre) ||
                !allMxcsrValues(capture.nativeRigidMotionSetRotationMxcsrSamplePost)) {
                result.error = "SetRotation MXCSR state is not stable across calls";
                return result;
            }
        }
        const auto abiObserverArraysAreZero = [&capture]() {
            return std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationAbiObserverEntryRipRvas,
                       [](std::uint64_t value) { return value == 0u; }) &&
                std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationAbiObserverPostRipRvas,
                       [](std::uint64_t value) { return value == 0u; }) &&
                std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationAbiObserverEntryReturnRvas,
                       [](std::uint64_t value) { return value == 0u; }) &&
                std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationAbiObserverEntryMxcsr,
                       [](std::uint32_t value) { return value == 0u; }) &&
                std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationAbiObserverPostMxcsr,
                       [](std::uint32_t value) { return value == 0u; }) &&
                std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationAbiObserverEntryGprRoles,
                       [](std::uint8_t value) { return value == 0u; }) &&
                std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationAbiObserverPostGprRoles,
                       [](std::uint8_t value) { return value == 0u; }) &&
                std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationAbiObserverEntryXmmBits,
                       [](std::uint32_t value) { return value == 0u; }) &&
                std::ranges::all_of(
                       capture.nativeRigidMotionSetRotationAbiObserverPostXmmBits,
                       [](std::uint32_t value) { return value == 0u; });
        };
        const bool abiObserverPresent =
            capture.nativeRigidMotionSetRotationAbiObserverPresent;
        if (!abiObserverPresent) {
            if (!capture.nativeRigidMotionSetRotationAbiObserverObservationKind.empty() ||
                capture.nativeRigidMotionSetRotationAbiObserverSampleCount != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverEntryAcceptedCount != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverPostAcceptedCount != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverReturnMismatchCount != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverReturnUnreadableCount != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverReentrantRejectCount != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverThreadRejectCount != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverOverflowRejectCount != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverEntrySiteRva != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverPostSiteRva != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverExpectedReturnRva != 0u ||
                !abiObserverArraysAreZero()) {
                result.error = "unpopulated SetRotation ABI observer fields are nonzero";
                return result;
            }
        } else {
            bool boundedRvas = true;
            for (std::size_t sample = 0u;
                 sample < kSetRotationAbiObserverSampleCount;
                 ++sample) {
                boundedRvas = boundedRvas &&
                    capture.nativeRigidMotionSetRotationAbiObserverEntryRipRvas[sample] ==
                        kSetRotationQuaternionHelperRva &&
                    capture.nativeRigidMotionSetRotationAbiObserverPostRipRvas[sample] ==
                        kSetRotationPostCallRva &&
                    capture.nativeRigidMotionSetRotationAbiObserverEntryReturnRvas[sample] ==
                        kSetRotationPostCallRva;
            }
            const auto validRole = [](std::uint8_t role) {
                return (role & static_cast<std::uint8_t>(~0x07u)) == 0u;
            };
            if (capture.status != CaptureStatus::ready ||
                !rotationResetRequired ||
                !capture.nativeRigidMotionSetRotationExperimentPresent ||
                capture.nativeRigidMotionSetRotationAbiObserverObservationKind !=
                    "verified-set-rotation-helper-entry-exit" ||
                capture.nativeRigidMotionSetRotationAbiObserverSampleCount !=
                    kSetRotationAbiObserverSampleCount ||
                capture.nativeRigidMotionSetRotationAbiObserverEntryAcceptedCount !=
                    kSetRotationAbiObserverSampleCount ||
                capture.nativeRigidMotionSetRotationAbiObserverPostAcceptedCount !=
                    kSetRotationAbiObserverSampleCount ||
                capture.nativeRigidMotionSetRotationAbiObserverReturnMismatchCount != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverReturnUnreadableCount != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverReentrantRejectCount != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverThreadRejectCount != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverOverflowRejectCount != 0u ||
                capture.nativeRigidMotionSetRotationAbiObserverEntrySiteRva !=
                    kSetRotationQuaternionHelperRva ||
                capture.nativeRigidMotionSetRotationAbiObserverPostSiteRva !=
                    kSetRotationPostCallRva ||
                capture.nativeRigidMotionSetRotationAbiObserverExpectedReturnRva !=
                    kSetRotationPostCallRva ||
                !boundedRvas ||
                !std::ranges::all_of(
                    capture.nativeRigidMotionSetRotationAbiObserverEntryGprRoles,
                    validRole) ||
                !std::ranges::all_of(
                    capture.nativeRigidMotionSetRotationAbiObserverPostGprRoles,
                    validRole)) {
                result.error = "SetRotation ABI observer evidence is malformed";
                return result;
            }
        }
        const auto setRotationRangeCount = std::ranges::count_if(
            capture.nativeRootShapeCodeRanges,
            [&capture](const CodeRangeSummary& range) {
                return range.role == "motion-set-rotation" &&
                    range.targetRva ==
                        capture.nativeRigidMotionSetRotationResolvedRva;
            });
        const auto populatedJumpRvas = std::ranges::count_if(
            capture.nativeRigidMotionSetRotationDirectJumpRvas,
            [](std::uint64_t value) { return value != 0u; });
        const auto adapterRangeCount = std::ranges::count_if(
            capture.nativeRootShapeCodeRanges,
            [&capture](const CodeRangeSummary& range) {
                return range.role == "motion-set-rotation-adapter" &&
                    std::ranges::find(
                        capture.nativeRigidMotionSetRotationDirectJumpRvas,
                        range.targetRva) !=
                    capture.nativeRigidMotionSetRotationDirectJumpRvas.end();
            });
        const bool validSetRotationTarget =
            capture.nativeRigidMotionSetRotationTargetPresent &&
            capture.nativeRigidMotionSetRotationSlotRva != 0u &&
            capture.nativeRigidMotionSetRotationResolvedRva != 0u &&
            capture.nativeRigidMotionSetRotationDirectJumpCount <=
                kMaximumDirectJumpHops &&
            populatedJumpRvas ==
                capture.nativeRigidMotionSetRotationDirectJumpCount &&
            adapterRangeCount ==
                capture.nativeRigidMotionSetRotationDirectJumpCount &&
            (capture.nativeRigidMotionSetRotationDirectJumpCount == 0u ||
             capture.nativeRigidMotionSetRotationDirectJumpRvas[0] ==
                 capture.nativeRigidMotionSetRotationSlotRva) &&
            setRotationRangeCount == 1;
        const bool emptySetRotationTarget =
            !capture.nativeRigidMotionSetRotationTargetPresent &&
            capture.nativeRigidMotionSetRotationSlotRva == 0u &&
            capture.nativeRigidMotionSetRotationResolvedRva == 0u &&
            capture.nativeRigidMotionSetRotationDirectJumpCount == 0u &&
            populatedJumpRvas == 0u && adapterRangeCount == 0 &&
            setRotationRangeCount == 0;
        if ((rotationResetRequired && !validSetRotationTarget) ||
            (!rotationResetRequired && !emptySetRotationTarget)) {
            result.error =
                "capture lacks the bounded pine04 SetRotation target";
            return result;
        }
        constexpr std::uint64_t kSetRotationImplementationRva = 0x0BE65D0u;
        constexpr std::uint64_t kSetRotationImplementationBeginRva =
            0x0BE65D0u;
        constexpr std::uint64_t kSetRotationImplementationEndRva =
            0x0BE665Bu;
        constexpr std::uint32_t kSetRotationImplementationSize = 139u;
        constexpr std::uint64_t kSetRotationQuaternionHelperRva = 0x0A89B70u;
        constexpr std::uint64_t kSetRotationQuaternionHelperBeginRva =
            0x0A89B70u;
        constexpr std::uint64_t kSetRotationQuaternionHelperEndRva =
            0x0A89C07u;
        constexpr std::uint32_t kSetRotationQuaternionHelperSize = 151u;
        constexpr std::uint64_t kSetRotationQuaternionHelperCallRva =
            0x0BE65FEu;
        const auto helperClosureRvas =
            capture.nativeRigidMotionSetRotationQuaternionHelperClosureRvas;
        const auto populatedHelperClosureRvas = std::ranges::count_if(
            helperClosureRvas,
            [](std::uint64_t value) { return value != 0u; });
        const auto helperRangeCount = std::ranges::count_if(
            capture.nativeRootShapeCodeRanges,
            [&capture](const CodeRangeSummary& range) {
                return range.role ==
                        "motion-set-rotation-quaternion-helper" &&
                    range.targetRva == capture.nativeRigidMotionSetRotationQuaternionHelperRva;
            });
        const auto finalRangeIt = std::ranges::find_if(
            capture.nativeRootShapeCodeRanges,
            [](const CodeRangeSummary& range) {
                return range.role == "motion-set-rotation" &&
                    range.targetRva == kSetRotationImplementationRva;
            });
        const auto helperRangeIt = std::ranges::find_if(
            capture.nativeRootShapeCodeRanges,
            [&capture](const CodeRangeSummary& range) {
                return range.role ==
                        "motion-set-rotation-quaternion-helper" &&
                    range.targetRva ==
                        capture.nativeRigidMotionSetRotationQuaternionHelperRva;
            });
        const auto helperClosureRangeCount = std::ranges::count_if(
            capture.nativeRootShapeCodeRanges,
            [](const CodeRangeSummary& range) {
                return range.role ==
                    "motion-set-rotation-quaternion-helper-closure";
            });
        const bool helperCallInFinalRange =
            finalRangeIt != capture.nativeRootShapeCodeRanges.end() &&
            capture.nativeRigidMotionSetRotationQuaternionHelperCallRva >=
                finalRangeIt->beginRva &&
            capture.nativeRigidMotionSetRotationQuaternionHelperCallRva <
                finalRangeIt->endRva;
        const bool exactFinalRange =
            finalRangeIt != capture.nativeRootShapeCodeRanges.end() &&
            capture.nativeRigidMotionSetRotationResolvedRva ==
                kSetRotationImplementationRva &&
            finalRangeIt->beginRva == kSetRotationImplementationBeginRva &&
            finalRangeIt->endRva == kSetRotationImplementationEndRva &&
            finalRangeIt->size == kSetRotationImplementationSize;
        const bool exactHelperRange =
            helperRangeIt != capture.nativeRootShapeCodeRanges.end() &&
            helperRangeIt->beginRva == kSetRotationQuaternionHelperBeginRva &&
            helperRangeIt->endRva == kSetRotationQuaternionHelperEndRva &&
            helperRangeIt->size == kSetRotationQuaternionHelperSize;
        const auto closureCount =
            capture.nativeRigidMotionSetRotationQuaternionHelperClosureCount;
        bool uniqueOrderedHelperClosure =
            closureCount > 0u && closureCount <= kMaximumDirectJumpHops &&
            helperClosureRvas[0] == kSetRotationQuaternionHelperRva;
        if (uniqueOrderedHelperClosure) {
            for (std::size_t index = 0u; index < closureCount; ++index) {
                const auto rva = helperClosureRvas[index];
                if (rva == 0u ||
                    std::ranges::count(
                        helperClosureRvas,
                        rva) != 1) {
                    uniqueOrderedHelperClosure = false;
                    break;
                }
                const auto expectedRole = index == 0u ?
                    "motion-set-rotation-quaternion-helper" :
                    "motion-set-rotation-quaternion-helper-closure";
                const auto matchingRanges = std::ranges::count_if(
                    capture.nativeRootShapeCodeRanges,
                    [rva, expectedRole](const CodeRangeSummary& range) {
                        return range.targetRva == rva &&
                            range.role == expectedRole;
                    });
                if (matchingRanges != 1) {
                    uniqueOrderedHelperClosure = false;
                    break;
                }
            }
            for (std::size_t index = closureCount;
                 index < helperClosureRvas.size();
                 ++index) {
                if (helperClosureRvas[index] != 0u) {
                    uniqueOrderedHelperClosure = false;
                    break;
                }
            }
        }
        const bool validQuaternionHelper =
            capture.nativeRigidMotionSetRotationQuaternionHelperPresent &&
            capture.nativeRigidMotionSetRotationQuaternionHelperRva ==
                kSetRotationQuaternionHelperRva &&
            capture.nativeRigidMotionSetRotationQuaternionHelperCallRva != 0u &&
            capture.nativeRigidMotionSetRotationQuaternionHelperCallRva ==
                kSetRotationQuaternionHelperCallRva &&
            capture.nativeRigidMotionSetRotationQuaternionHelperClosureCount >
                0u &&
            closureCount <= kMaximumDirectJumpHops &&
            populatedHelperClosureRvas ==
                closureCount &&
            helperClosureRvas[0] ==
                capture.nativeRigidMotionSetRotationQuaternionHelperRva &&
            helperRangeCount == 1 &&
            helperClosureRangeCount + 1 == closureCount &&
            exactFinalRange && exactHelperRange &&
            helperCallInFinalRange && uniqueOrderedHelperClosure;
        const bool emptyQuaternionHelper =
            !capture.nativeRigidMotionSetRotationQuaternionHelperPresent &&
            capture.nativeRigidMotionSetRotationQuaternionHelperRva == 0u &&
            capture.nativeRigidMotionSetRotationQuaternionHelperCallRva == 0u &&
            capture.nativeRigidMotionSetRotationQuaternionHelperClosureCount ==
                0u &&
            populatedHelperClosureRvas == 0;
        const bool partialQuaternionHelper =
            !capture.nativeRigidMotionSetRotationQuaternionHelperPresent &&
            capture.nativeRigidMotionSetRotationQuaternionHelperRva == 0u &&
            capture.nativeRigidMotionSetRotationQuaternionHelperClosureCount <=
                kMaximumDirectJumpHops &&
            populatedHelperClosureRvas ==
                capture.nativeRigidMotionSetRotationQuaternionHelperClosureCount &&
            (capture.nativeRigidMotionSetRotationQuaternionHelperClosureCount ==
                0u ||
             (capture.nativeRigidMotionSetRotationQuaternionHelperCallRva != 0u &&
              helperClosureRvas[0] == 0u));
        if ((rotationResetRequired && !validQuaternionHelper) ||
            (!rotationResetRequired && !emptyQuaternionHelper) ||
            (capture.status != CaptureStatus::ready &&
             !validQuaternionHelper && !emptyQuaternionHelper &&
             !partialQuaternionHelper)) {
            result.error =
                "capture lacks the bounded SetRotation quaternion helper";
            return result;
        }
        if (capture.nativeRootShapeVtableMatch ==
            "hkScaledMoppBvTreeShape") {
            if (!capture.nativeRootShapeContainerPresent ||
                capture.nativeRootShapeContainerType !=
                    "hkpSingleShapeContainer" ||
                capture.nativeRootShapeContainerVtableRva == 0u ||
                capture.nativeRootShapeContainerVtableMatch !=
                    "hkpSingleShapeContainer" ||
                capture.nativeRootShapeContainerOffset < 0 ||
                capture.nativeRootShapeContainerOffset > 0x1000 ||
                capture.nativeRootShapeContainerChildOffset != 0x8u ||
                !capture.nativeRootShapeChildPresent ||
                capture.nativeRootShapeChildVtableRva == 0u ||
                capture.nativeRootShapeChildVtableMatch.empty() ||
                capture.nativeRootShapeChildVtableMatch == "unmatched" ||
                !capture.nativeRootShapeChildUserDataPresent ||
                capture.nativeRootShapeChildUserDataVtableRva == 0u ||
                capture.nativeRootShapeChildUserDataVtableMatch !=
                    "bhkCompressedMeshShape") {
                result.error = "capture lacks scaled MOPP child boundary evidence";
                return result;
            }
        }
        const bool capsuleCapture =
            capture.nativeRootShapeVtableMatch == "hkpCapsuleShape";
        if (capsuleCapture) {
            const auto expectedCodeRangeCount = rotationResetRequired ?
                2u +
                    capture.nativeRigidMotionSetRotationDirectJumpCount +
                    capture.nativeRigidMotionSetRotationQuaternionHelperClosureCount :
                1u;
            if (capture.nativeRootShapeCodeRanges.size() !=
                expectedCodeRangeCount) {
                result.error = "capture has unexpected capsule code-range closure";
                return result;
            }
            const auto validAabb = [](
                const std::array<std::uint32_t, 3>& minimum,
                const std::array<std::uint32_t, 3>& maximum) {
                for (std::size_t axis = 0u; axis < minimum.size(); ++axis) {
                    if (!IsFiniteFloatBits(minimum[axis]) ||
                        !IsFiniteFloatBits(maximum[axis]) ||
                        std::bit_cast<float>(minimum[axis]) >
                            std::bit_cast<float>(maximum[axis])) {
                        return false;
                    }
                }
                return true;
            };
            const auto validRays = [&capture, &path]() {
                const std::array<std::uint32_t, kCapsuleRayCount>*
                    expectedHits{};
                const std::array<std::uint32_t, kCapsuleRayCount>*
                    expectedExtraInfo{};
                if (path.normalized == kCapsulePine05FixturePath) {
                    expectedHits = &kCapsulePineRayHitBits;
                    expectedExtraInfo = &kCapsulePine05RayExtraInfoBits;
                } else if (path.normalized == kCapsulePine04FixturePath) {
                    expectedHits = &kCapsulePineRayHitBits;
                    expectedExtraInfo = &kCapsulePine04RayExtraInfoBits;
                } else if (path.normalized == kCapsuleTranslatedFixturePath) {
                    expectedHits = &kCapsuleTranslatedRayHitBits;
                    expectedExtraInfo = &kCapsuleTranslatedRayExtraInfoBits;
                } else if (path.normalized == kCapsuleFish04FixturePath) {
                    expectedHits = &kCapsuleFish04RayHitBits;
                    expectedExtraInfo = &kCapsuleFish04RayExtraInfoBits;
                } else if (path.normalized == kCapsuleKagrumezFixturePath) {
                    expectedHits = &kCapsuleKagrumezRayHitBits;
                    expectedExtraInfo = &kCapsuleKagrumezRayExtraInfoBits;
                } else {
                    return false;
                }
                if (!capture.nativeCapsuleRaysPresent ||
                    capture.nativeCapsuleRayFromBits !=
                        kCapsuleRayFromBits ||
                    capture.nativeCapsuleRayToBits != kCapsuleRayToBits ||
                    capture.nativeCapsuleRayInitialFractionBits !=
                        kCapsuleRayInitialFractionBits ||
                    capture.nativeCapsuleRayHitBits != *expectedHits ||
                    !std::ranges::all_of(
                        capture.nativeCapsuleRayShapeKeyBits,
                        [](std::uint32_t value) {
                            return value == UINT32_MAX;
                        }) ||
                    !std::ranges::all_of(
                        capture.nativeCapsuleRayHierarchyKeyBits,
                        [](std::uint32_t value) {
                            return value == UINT32_MAX;
                        }) ||
                    !std::ranges::all_of(
                        capture.nativeCapsuleRayHierarchyIndexBits,
                        [](std::uint32_t value) { return value == 0u; })) {
                    return false;
                }
                for (std::size_t ray = 0u; ray < expectedHits->size(); ++ray) {
                    const auto extraInfo =
                        capture.nativeCapsuleRayExtraInfoBits[ray];
                    if (extraInfo != (*expectedExtraInfo)[ray]) {
                        return false;
                    }
                    const auto initialFraction = std::bit_cast<float>(
                        capture.nativeCapsuleRayInitialFractionBits[ray]);
                    const auto fraction = std::bit_cast<float>(
                        capture.nativeCapsuleRayFractionBits[ray]);
                    const auto hierarchyIndex = std::bit_cast<std::int32_t>(
                        capture.nativeCapsuleRayHierarchyIndexBits[ray]);
                    if (!std::isfinite(initialFraction) ||
                        initialFraction <= 0.0F || initialFraction > 1.0F ||
                        !std::isfinite(fraction) || fraction < 0.0F ||
                        fraction > initialFraction || hierarchyIndex < 0 ||
                        hierarchyIndex >= static_cast<std::int32_t>(
                            kCapsuleRayHierarchyDepth)) {
                        return false;
                    }
                    const auto normalOffset = ray * 3u;
                    if ((*expectedHits)[ray] != 0u) {
                        if (fraction >= initialFraction) {
                            return false;
                        }
                        for (std::size_t axis = 0u; axis < 3u; ++axis) {
                            if (!IsFiniteFloatBits(
                                    capture.nativeCapsuleRayNormalBits[
                                        normalOffset + axis])) {
                                return false;
                            }
                        }
                    } else {
                        if (capture.nativeCapsuleRayFractionBits[ray] !=
                            capture.nativeCapsuleRayInitialFractionBits[ray]) {
                            return false;
                        }
                        for (std::size_t axis = 0u; axis < 3u; ++axis) {
                            if (!std::isnan(std::bit_cast<float>(
                                    capture.nativeCapsuleRayNormalBits[
                                        normalOffset + axis]))) {
                                return false;
                            }
                        }
                    }
                }
                return true;
            };
            const auto validRayCodeRange = [&capture]() {
                return capture.nativeRootShapeVtableTargets.size() > 8u &&
                    std::ranges::count_if(
                        capture.nativeRootShapeCodeRanges,
                        [&capture](const CodeRangeSummary& range) {
                            return range.role == "capsule-cast-ray" &&
                                range.targetRva ==
                                    capture.nativeRootShapeVtableTargets[8].rva;
                        }) == 1;
            };
            if (capture.nativeRootShapeType != "hkpCapsuleShape" ||
                !capture.nativeCapsuleFieldsPresent ||
                !IsFiniteFloatBits(capture.nativeCapsuleRadiusBits) ||
                std::bit_cast<float>(capture.nativeCapsuleRadiusBits) < 0.0F ||
                !std::ranges::all_of(
                    capture.nativeCapsuleVertexABits,
                    IsFiniteFloatBits) ||
                !std::ranges::all_of(
                    capture.nativeCapsuleVertexBBits,
                    IsFiniteFloatBits) ||
                !capture.nativeCapsuleAabbsPresent ||
                capture.nativeCapsuleAabbToleranceBits != 0u ||
                !validAabb(
                    capture.nativeCapsuleIdentityAabbMinBits,
                    capture.nativeCapsuleIdentityAabbMaxBits) ||
                !validAabb(
                    capture.nativeCapsuleMotionAabbMinBits,
                    capture.nativeCapsuleMotionAabbMaxBits) ||
                !capture.nativeCapsuleDistinguishingAabbPresent ||
                capture.nativeCapsuleDistinguishingRotationBits !=
                    kCapsuleDistinguishingRotationBits ||
                capture.nativeCapsuleDistinguishingTranslationBits !=
                    kCapsuleDistinguishingTranslationBits ||
                !validAabb(
                    capture.nativeCapsuleDistinguishingAabbMinBits,
                    capture.nativeCapsuleDistinguishingAabbMaxBits) ||
                !validRays() || !validRayCodeRange() ||
                !IsFiniteFloatBits(capture.nativeWorldScaleBits) ||
                !IsFiniteFloatBits(capture.nativeWorldScaleInverseBits) ||
                std::bit_cast<float>(capture.nativeWorldScaleBits) <= 0.0F ||
                std::bit_cast<float>(
                    capture.nativeWorldScaleInverseBits) <= 0.0F ||
                !capture.moppType.empty() ||
                !capture.compressedShapeType.empty() ||
                capture.moppChildPresent ||
                capture.compressedWrapperPresent ||
                capture.compressedDataPresent ||
                capture.moppDataBytes != 0u || !capture.moppDigest.empty()) {
                result.error = "capture lacks exact native capsule field evidence";
                return result;
            }
        } else if (capture.moppType.empty() ||
                   capture.compressedShapeType.empty() ||
                   !capture.moppChildPresent ||
                   !capture.compressedWrapperPresent ||
                   !capture.compressedDataPresent ||
                   capture.nativeCapsuleFieldsPresent ||
                   capture.nativeCapsuleAabbsPresent ||
                   capture.nativeCapsuleAabbToleranceBits != 0u ||
                   std::ranges::any_of(
                       capture.nativeCapsuleIdentityAabbMinBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleIdentityAabbMaxBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleMotionAabbMinBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleMotionAabbMaxBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   capture.nativeCapsuleDistinguishingAabbPresent ||
                   std::ranges::any_of(
                       capture.nativeCapsuleDistinguishingRotationBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleDistinguishingTranslationBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleDistinguishingAabbMinBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleDistinguishingAabbMaxBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   capture.nativeCapsuleRaysPresent ||
                   std::ranges::any_of(
                       capture.nativeCapsuleRayFromBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleRayToBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleRayInitialFractionBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleRayHitBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleRayNormalBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleRayFractionBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleRayExtraInfoBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleRayShapeKeyBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleRayHierarchyKeyBits,
                       [](std::uint32_t value) { return value != 0u; }) ||
                   std::ranges::any_of(
                       capture.nativeCapsuleRayHierarchyIndexBits,
                       [](std::uint32_t value) { return value != 0u; })) {
            result.error = "capture lacks a complete MOPP/compressed chain";
            return result;
        }
        for (const auto& target : capture.nativeRootShapeVtableTargets) {
            if (target.rva == 0u || target.classification.empty()) {
                result.error = "capture has malformed native vtable target evidence";
                return result;
            }
        }
        for (const auto& target : capture.nativeRootShapeContainerVtableTargets) {
            if ((target.rva == 0u && target.classification != "null") ||
                target.classification.empty()) {
                result.error =
                    "capture has malformed container vtable target evidence";
                return result;
            }
        }
        for (const auto& base : capture.nativeRootShapeRttiBases) {
            if (base.typeName.empty()) {
                result.error = "capture has malformed native RTTI base evidence";
                return result;
            }
        }
        if (capture.nativeRootShapeCodeRanges.size() > kMaximumCodeRanges) {
            result.error = "capture has too many loaded code ranges";
            return result;
        }
        std::size_t aggregateCodeBytes = 0u;
        for (std::size_t index = 0u;
             index < capture.nativeRootShapeCodeRanges.size(); ++index) {
            const auto& range = capture.nativeRootShapeCodeRanges[index];
            if (range.role.empty() || range.targetRva == 0u ||
                range.beginRva >= range.endRva || range.size == 0u ||
                range.size > kMaximumCodeRangeBytes ||
                range.targetRva < range.beginRva ||
                range.targetRva >= range.endRva ||
                range.endRva - range.beginRva != range.size ||
                range.rawDumpWritten ||
                !IsHexDigest(range.digest) ||
                !IsAggregateWithinLimit(
                    aggregateCodeBytes,
                    range.size,
                    kMaximumCodeAggregateBytes)) {
                result.error = "capture has malformed loaded code range";
                return result;
            }
            for (std::size_t prior = 0u; prior < index; ++prior) {
                if (capture.nativeRootShapeCodeRanges[prior].targetRva ==
                    range.targetRva) {
                    result.error = "capture has duplicate loaded code target";
                    return result;
                }
            }
            aggregateCodeBytes += range.size;
        }
        if (!capsuleCapture &&
            (capture.moppDataBytes == 0u ||
             capture.moppDataBytes > kMaximumMoppBytes ||
             !IsHexDigest(capture.moppDigest))) {
            result.error = "capture MOPP data is missing or unbounded";
            return result;
        }

        const auto validateArray = [&](const ArraySummary& array,
                                       std::string_view name) {
            if (array.count > kMaximumArrayElements ||
                array.capacity < array.count ||
                !IsHexDigest(array.digest)) {
                result.error = std::string("invalid ") + std::string(name) +
                    " array summary";
                return false;
            }
            return true;
        };
        if (capsuleCapture) {
            const auto isEmpty = [](const ArraySummary& array) {
                return array.count == 0u && array.capacity == 0u &&
                    array.digest.empty();
            };
            if (!isEmpty(capture.materials32) ||
                !isEmpty(capture.materials16) ||
                !isEmpty(capture.materials8) ||
                !isEmpty(capture.transforms) ||
                !isEmpty(capture.bigVertices) ||
                !isEmpty(capture.bigTriangles) ||
                !isEmpty(capture.chunks) ||
                !isEmpty(capture.convexPieces) ||
                !capture.transformValues.empty() ||
                !capture.chunkValues.empty()) {
                result.error = "native capsule capture contains MOPP array data";
                return result;
            }
        } else if (!validateArray(capture.materials32, "materials32") ||
                   !validateArray(capture.materials16, "materials16") ||
                   !validateArray(capture.materials8, "materials8") ||
                   !validateArray(capture.transforms, "transforms") ||
                   !validateArray(capture.bigVertices, "bigVertices") ||
                   !validateArray(capture.bigTriangles, "bigTriangles") ||
                   !validateArray(capture.chunks, "chunks") ||
                   !validateArray(capture.convexPieces, "convexPieces")) {
            return result;
        }
        if (capture.transformValues.size() != capture.transforms.count ||
            capture.chunkValues.size() != capture.chunks.count ||
            capture.transformValues.size() > kMaximumArrayElements ||
            capture.chunkValues.size() > kMaximumArrayElements) {
            result.error = "captured array elements are truncated";
            return result;
        }
        for (const auto& chunk : capture.chunkValues) {
            if (chunk.transformIndex >= capture.transforms.count) {
                result.error = "chunk transform index is out of range";
                return result;
            }
        }
        result.valid = true;
        return result;
    }

    std::string CaptureStatusName(CaptureStatus status)
    {
        switch (status) {
        case CaptureStatus::ready: return "ready";
        case CaptureStatus::invalidInput: return "invalid-input";
        case CaptureStatus::demandError: return "demand-error";
        case CaptureStatus::unsupportedType: return "unsupported-type";
        case CaptureStatus::unreadable: return "unreadable";
        case CaptureStatus::truncated: return "truncated";
        case CaptureStatus::mutation: return "mutation";
        }
        return "unknown";
    }

    std::string SemanticDigest(const CaptureRecord& capture)
    {
        if (!ValidateCapture(capture).valid) {
            return {};
        }
        return DiagnosticDigest(capture);
    }

    std::string DiagnosticDigest(const CaptureRecord& capture)
    {
        std::string canonical;
        canonical.reserve(4096u);
        AppendU32(canonical, static_cast<std::uint32_t>(capture.status));
        AppendU32(canonical, capture.demandError);
        AppendBool(canonical, capture.rootPresent);
        AppendBool(canonical, capture.rootParentNull);
        AppendBool(canonical, capture.rootUserDataNull);
        AppendU32(canonical, capture.sceneObjectCount);
        AppendU32(canonical, capture.maximumDepth);
        AppendU32(canonical, capture.collisionOwnerCount);
        AppendString(canonical, capture.collisionObjectType);
        AppendString(canonical, capture.bodyType);
        AppendString(canonical, capture.nativeRigidType);
        AppendString(canonical, capture.nativeRootShapeType);
        AppendString(canonical, capture.moppType);
        AppendString(canonical, capture.compressedShapeType);
        AppendString(canonical, capture.nativeRootShapeVtableModule);
        AppendU64(canonical, capture.nativeRootShapeVtableRva);
        AppendString(canonical, capture.nativeRootShapeVtableMatch);
        AppendU64(canonical, capture.nativeRootShapeVtableAddressLibraryId);
        AppendBool(canonical, capture.nativeRootShapeVtableTargetsComplete);
        AppendVtableTargets(canonical, capture.nativeRootShapeVtableTargets);
        AppendString(canonical, capture.nativeRootShapeVtableDigest);
        AppendString(canonical, capture.nativeRootShapeRttiType);
        AppendRttiBases(canonical, capture.nativeRootShapeRttiBases);
        AppendBool(canonical, capture.nativeRootShapeContainerPresent);
        AppendString(canonical, capture.nativeRootShapeContainerType);
        AppendU64(canonical, capture.nativeRootShapeContainerVtableRva);
        AppendString(canonical, capture.nativeRootShapeContainerVtableMatch);
        AppendI64(canonical, capture.nativeRootShapeContainerOffset);
        AppendU32(canonical, capture.nativeRootShapeContainerChildOffset);
        AppendBool(canonical, capture.nativeRootShapeChildPresent);
        AppendU32(canonical, capture.nativeRootShapeChildRuntimeType);
        AppendU64(canonical, capture.nativeRootShapeChildVtableRva);
        AppendString(canonical, capture.nativeRootShapeChildVtableMatch);
        AppendBool(canonical, capture.nativeRootShapeChildUserDataPresent);
        AppendU64(canonical, capture.nativeRootShapeChildUserDataVtableRva);
        AppendString(canonical, capture.nativeRootShapeChildUserDataVtableMatch);
        AppendBool(canonical,
                   capture.nativeRootShapeContainerVtableTargetsComplete);
        AppendVtableTargets(
            canonical,
            capture.nativeRootShapeContainerVtableTargets);
        AppendString(canonical, capture.nativeRootShapeContainerVtableDigest);
        AppendCodeRanges(canonical, capture.nativeRootShapeCodeRanges);
        AppendBool(canonical, capture.collisionSceneObjectMatches);
        AppendBool(canonical, capture.collisionOwnerTransformsPresent);
        for (const auto bits : capture.collisionOwnerLocalRotationBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.collisionOwnerLocalTranslationBits)
            AppendU32(canonical, bits);
        AppendU32(canonical, capture.collisionOwnerLocalScaleBits);
        for (const auto bits : capture.collisionOwnerWorldRotationBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.collisionOwnerWorldTranslationBits)
            AppendU32(canonical, bits);
        AppendU32(canonical, capture.collisionOwnerWorldScaleBits);
        AppendBool(canonical, capture.bodyWorldNull);
        AppendBool(canonical, capture.bodyUserDataNull);
        AppendBool(canonical, capture.nativeRigidVtableMatched);
        AppendBool(canonical, capture.nativeRigidMotionTransformPresent);
        for (const auto bits : capture.nativeRigidMotionRotationBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeRigidMotionTranslationBits)
            AppendU32(canonical, bits);
        AppendBool(canonical, capture.nativeRigidMotionQuaternionsPresent);
        for (const auto bits : capture.nativeRigidMotionQuaternion0Bits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeRigidMotionQuaternion1Bits)
            AppendU32(canonical, bits);
        AppendBool(canonical, capture.nativeRigidMotionRotationResetPresent);
        for (const auto bits :
             capture.nativeRigidMotionIdentityResetRotationBits)
            AppendU32(canonical, bits);
        for (const auto bits :
             capture.nativeRigidMotionIdentityResetQuaternion0Bits)
            AppendU32(canonical, bits);
        for (const auto bits :
             capture.nativeRigidMotionIdentityResetQuaternion1Bits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeRigidMotionRestoredRotationBits)
            AppendU32(canonical, bits);
        for (const auto bits :
             capture.nativeRigidMotionRestoredQuaternion0Bits)
            AppendU32(canonical, bits);
        for (const auto bits :
             capture.nativeRigidMotionRestoredQuaternion1Bits)
            AppendU32(canonical, bits);
        AppendBool(
            canonical,
            capture.nativeRigidMotionSetRotationExperimentPresent);
        AppendBool(
            canonical,
            capture.nativeRigidMotionSetRotationTraceDiscriminatorPresent);
        AppendString(
            canonical,
            capture.nativeRigidMotionSetRotationTraceDiscriminatorObservationKind);
        if (capture.nativeRigidMotionSetRotationM00DiscriminatorPresent) {
            AppendBool(canonical, true);
            AppendString(
                canonical,
                capture.nativeRigidMotionSetRotationM00DiscriminatorObservationKind);
        }
        if (capture.nativeRigidMotionSetRotationBranchTriadPresent) {
            AppendBool(canonical, true);
            AppendString(
                canonical,
                capture.nativeRigidMotionSetRotationBranchTriadRole);
            AppendString(
                canonical,
                capture.nativeRigidMotionSetRotationBranchTriadBranch);
            AppendString(
                canonical,
                capture.nativeRigidMotionSetRotationBranchTriadObservationKind);
            for (const auto bits :
                 capture.nativeRigidMotionSetRotationBranchTriadMatrixBits)
                AppendU32(canonical, bits);
        }
        AppendString(
            canonical,
            capture.nativeRigidMotionSetRotationExperimentObservationKind);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationExperimentSampleCount);
        for (const auto bits :
             capture.nativeRigidMotionSetRotationExperimentOriginalMatrixBits)
            AppendU32(canonical, bits);
        for (const auto bits :
             capture.nativeRigidMotionSetRotationExperimentRestoredMatrixBits)
            AppendU32(canonical, bits);
        for (const auto bits :
             capture.nativeRigidMotionSetRotationExperimentInputQuaternionBits)
            AppendU32(canonical, bits);
        for (const auto bits :
             capture.nativeRigidMotionSetRotationExperimentOutputMatrixBits)
            AppendU32(canonical, bits);
        for (const auto bits :
             capture.nativeRigidMotionSetRotationExperimentOutputTranslationBits)
            AppendU32(canonical, bits);
        AppendBool(
            canonical,
            capture.nativeRigidMotionSetRotationRangeNonaliasPresent);
        AppendString(
            canonical,
            capture.nativeRigidMotionSetRotationRangeNonaliasObservationKind);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationRangeNonaliasSampleCount);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationRangeNonaliasSourceRangeBytes);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationRangeNonaliasDestinationRangeBytes);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationRangeNonaliasPreAcceptedCount);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationRangeNonaliasPostAcceptedCount);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationRangeNonaliasOverlapRejectCount);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationRangeNonaliasOverflowRejectCount);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationRangeNonaliasRefusalCount);
        AppendBool(
            canonical,
            capture.nativeRigidMotionSetRotationConstantOperandsPresent);
        AppendString(
            canonical,
            capture.nativeRigidMotionSetRotationConstantOperandsObservationKind);
        AppendString(
            canonical,
            capture.nativeRigidMotionSetRotationConstantOperandsSectionKind);
        for (const auto rva :
             capture.nativeRigidMotionSetRotationConstantOperandRvas)
            AppendU64(canonical, rva);
        for (const auto& digest :
             capture.nativeRigidMotionSetRotationConstantOperandDigests)
            AppendString(canonical, digest);
        for (const auto bits :
             capture.nativeRigidMotionSetRotationConstantOperandBits)
            AppendU32(canonical, bits);
        AppendBool(
            canonical,
            capture.nativeRigidMotionSetRotationMxcsrPresent);
        AppendString(
            canonical,
            capture.nativeRigidMotionSetRotationMxcsrObservationKind);
        for (const auto value :
             capture.nativeRigidMotionSetRotationMxcsrBoundaryPre)
            AppendU32(canonical, value);
        for (const auto value :
             capture.nativeRigidMotionSetRotationMxcsrBoundaryPost)
            AppendU32(canonical, value);
        for (const auto value :
             capture.nativeRigidMotionSetRotationMxcsrIdentityResetPre)
            AppendU32(canonical, value);
        for (const auto value :
             capture.nativeRigidMotionSetRotationMxcsrIdentityResetPost)
            AppendU32(canonical, value);
        for (const auto value :
             capture.nativeRigidMotionSetRotationMxcsrSamplePre)
            AppendU32(canonical, value);
        for (const auto value :
             capture.nativeRigidMotionSetRotationMxcsrSamplePost)
            AppendU32(canonical, value);
        AppendBool(
            canonical,
            capture.nativeRigidMotionSetRotationAbiObserverPresent);
        AppendString(
            canonical,
            capture.nativeRigidMotionSetRotationAbiObserverObservationKind);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationAbiObserverSampleCount);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationAbiObserverEntryAcceptedCount);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationAbiObserverPostAcceptedCount);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationAbiObserverReturnMismatchCount);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationAbiObserverReturnUnreadableCount);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationAbiObserverReentrantRejectCount);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationAbiObserverThreadRejectCount);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationAbiObserverOverflowRejectCount);
        AppendU64(
            canonical,
            capture.nativeRigidMotionSetRotationAbiObserverEntrySiteRva);
        AppendU64(
            canonical,
            capture.nativeRigidMotionSetRotationAbiObserverPostSiteRva);
        AppendU64(
            canonical,
            capture.nativeRigidMotionSetRotationAbiObserverExpectedReturnRva);
        for (const auto value :
             capture.nativeRigidMotionSetRotationAbiObserverEntryRipRvas)
            AppendU64(canonical, value);
        for (const auto value :
             capture.nativeRigidMotionSetRotationAbiObserverPostRipRvas)
            AppendU64(canonical, value);
        for (const auto value :
             capture.nativeRigidMotionSetRotationAbiObserverEntryReturnRvas)
            AppendU64(canonical, value);
        for (const auto value :
             capture.nativeRigidMotionSetRotationAbiObserverEntryMxcsr)
            AppendU32(canonical, value);
        for (const auto value :
             capture.nativeRigidMotionSetRotationAbiObserverPostMxcsr)
            AppendU32(canonical, value);
        for (const auto value :
             capture.nativeRigidMotionSetRotationAbiObserverEntryGprRoles)
            AppendU32(canonical, value);
        for (const auto value :
             capture.nativeRigidMotionSetRotationAbiObserverPostGprRoles)
            AppendU32(canonical, value);
        for (const auto value :
             capture.nativeRigidMotionSetRotationAbiObserverEntryXmmBits)
            AppendU32(canonical, value);
        for (const auto value :
             capture.nativeRigidMotionSetRotationAbiObserverPostXmmBits)
            AppendU32(canonical, value);
        AppendBool(
            canonical,
            capture.nativeRigidMotionSetRotationTargetPresent);
        AppendU64(
            canonical,
            capture.nativeRigidMotionSetRotationSlotRva);
        AppendU64(
            canonical,
            capture.nativeRigidMotionSetRotationResolvedRva);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationDirectJumpCount);
        for (const auto rva :
             capture.nativeRigidMotionSetRotationDirectJumpRvas)
            AppendU64(canonical, rva);
        AppendBool(
            canonical,
            capture.nativeRigidMotionSetRotationQuaternionHelperPresent);
        AppendU64(
            canonical,
            capture.nativeRigidMotionSetRotationQuaternionHelperRva);
        AppendU64(
            canonical,
            capture.nativeRigidMotionSetRotationQuaternionHelperCallRva);
        AppendU32(
            canonical,
            capture.nativeRigidMotionSetRotationQuaternionHelperClosureCount);
        for (const auto rva :
             capture.nativeRigidMotionSetRotationQuaternionHelperClosureRvas)
            AppendU64(canonical, rva);
        AppendBool(canonical, capture.nativeRootShapePresent);
        AppendU32(canonical, capture.nativeRootShapeRuntimeType);
        AppendBool(canonical, capture.nativeCapsuleFieldsPresent);
        AppendU32(canonical, capture.nativeCapsuleRadiusBits);
        for (const auto bits : capture.nativeCapsuleVertexABits) {
            AppendU32(canonical, bits);
        }
        for (const auto bits : capture.nativeCapsuleVertexBBits) {
            AppendU32(canonical, bits);
        }
        AppendBool(canonical, capture.nativeCapsuleAabbsPresent);
        AppendU32(canonical, capture.nativeCapsuleAabbToleranceBits);
        for (const auto bits : capture.nativeCapsuleIdentityAabbMinBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeCapsuleIdentityAabbMaxBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeCapsuleMotionAabbMinBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeCapsuleMotionAabbMaxBits)
            AppendU32(canonical, bits);
        AppendBool(canonical, capture.nativeCapsuleDistinguishingAabbPresent);
        for (const auto bits :
             capture.nativeCapsuleDistinguishingRotationBits)
            AppendU32(canonical, bits);
        for (const auto bits :
             capture.nativeCapsuleDistinguishingTranslationBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeCapsuleDistinguishingAabbMinBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeCapsuleDistinguishingAabbMaxBits)
            AppendU32(canonical, bits);
        AppendBool(canonical, capture.nativeCapsuleRaysPresent);
        for (const auto bits : capture.nativeCapsuleRayFromBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeCapsuleRayToBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeCapsuleRayInitialFractionBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeCapsuleRayHitBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeCapsuleRayNormalBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeCapsuleRayFractionBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeCapsuleRayExtraInfoBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeCapsuleRayShapeKeyBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeCapsuleRayHierarchyKeyBits)
            AppendU32(canonical, bits);
        for (const auto bits : capture.nativeCapsuleRayHierarchyIndexBits)
            AppendU32(canonical, bits);
        AppendU32(canonical, capture.nativeWorldScaleBits);
        AppendU32(canonical, capture.nativeWorldScaleInverseBits);
        AppendBool(canonical, capture.moppChildPresent);
        AppendBool(canonical, capture.compressedWrapperPresent);
        AppendBool(canonical, capture.compressedDataPresent);
        AppendU32(canonical, capture.collisionFlags);
        AppendU32(canonical, capture.moppDataBytes);
        AppendString(canonical, capture.moppDigest);
        for (const auto bits : capture.moppCodeInfo) {
            AppendU32(canonical, bits);
        }
        AppendArray(canonical, capture.materials32);
        AppendArray(canonical, capture.materials16);
        AppendArray(canonical, capture.materials8);
        AppendArray(canonical, capture.transforms);
        AppendArray(canonical, capture.bigVertices);
        AppendArray(canonical, capture.bigTriangles);
        AppendArray(canonical, capture.chunks);
        AppendArray(canonical, capture.convexPieces);
        AppendTransforms(canonical, capture.transformValues);
        AppendChunks(canonical, capture.chunkValues);
        return Sha256Hex(std::as_bytes(std::span(canonical)));
    }

    bool SemanticallyEqual(
        const CaptureRecord& left,
        const CaptureRecord& right)
    {
        const auto leftDigest = SemanticDigest(left);
        return !leftDigest.empty() && leftDigest == SemanticDigest(right);
    }

    std::string Sha256Hex(std::span<const std::byte> bytes)
    {
        Sha256 sha;
        sha.Update(bytes);
        const auto digest = sha.Final();
        std::string output;
        output.reserve(64u);
        for (const auto byte : digest) {
            constexpr char digits[] = "0123456789abcdef";
            output.push_back(digits[(byte >> 4u) & 0x0Fu]);
            output.push_back(digits[byte & 0x0Fu]);
        }
        return output;
    }

    std::array<std::uint8_t, 32u> Sha256Bytes(
        std::span<const std::byte> bytes) noexcept
    {
        Sha256 sha;
        sha.Update(bytes);
        return sha.Final();
    }

    std::string ToJson(const CaptureRecord& capture)
    {
        std::string output;
        output.reserve(8192u);
        output.append("{\"schema\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationBranchTriadPresent ?
                kBranchTriadCaptureSchemaVersion :
                capture.nativeRigidMotionSetRotationM00DiscriminatorPresent ?
                    kM00CaptureSchemaVersion : kCaptureSchemaVersion));
        output.append(",\"event\":\"collision-loader-capture\",\"status\":");
        AppendJsonString(output, CaptureStatusName(capture.status));
        output.append(",\"model_path\":");
        AppendJsonString(output, capture.modelPath);
        output.append(",\"demand_error\":");
        output.append(std::to_string(capture.demandError));
        output.append(",\"root_present\":");
        AppendJsonBool(output, capture.rootPresent);
        output.append(",\"root_parent_null\":");
        AppendJsonBool(output, capture.rootParentNull);
        output.append(",\"root_user_data_null\":");
        AppendJsonBool(output, capture.rootUserDataNull);
        output.append(",\"scene_object_count\":");
        output.append(std::to_string(capture.sceneObjectCount));
        output.append(",\"maximum_depth\":");
        output.append(std::to_string(capture.maximumDepth));
        output.append(",\"collision_owner_count\":");
        output.append(std::to_string(capture.collisionOwnerCount));
        const auto appendType = [&](const char* name, std::string_view value) {
            output.append(",\"");
            output.append(name);
            output.append("\":");
            AppendJsonString(output, value);
        };
        appendType("collision_object_type", capture.collisionObjectType);
        appendType("body_type", capture.bodyType);
        appendType("native_rigid_type", capture.nativeRigidType);
        appendType("native_root_shape_type", capture.nativeRootShapeType);
        appendType("mopp_type", capture.moppType);
        appendType("compressed_shape_type", capture.compressedShapeType);
        appendType("native_root_shape_vtable_module",
                   capture.nativeRootShapeVtableModule);
        output.append(",\"native_root_shape_vtable_rva\":");
        output.append(std::to_string(capture.nativeRootShapeVtableRva));
        appendType("native_root_shape_vtable_match",
                   capture.nativeRootShapeVtableMatch);
        output.append(",\"native_root_shape_vtable_address_library_id\":");
        output.append(std::to_string(
            capture.nativeRootShapeVtableAddressLibraryId));
        output.append(",\"native_root_shape_vtable_targets_complete\":");
        AppendJsonBool(output, capture.nativeRootShapeVtableTargetsComplete);
        output.append(",\"native_root_shape_vtable_targets\":");
        AppendJsonVtableTargets(output, capture.nativeRootShapeVtableTargets);
        output.append(",\"native_root_shape_vtable_digest\":");
        AppendJsonString(output, capture.nativeRootShapeVtableDigest);
        appendType("native_root_shape_rtti_type",
                   capture.nativeRootShapeRttiType);
        output.append(",\"native_root_shape_rtti_bases\":");
        AppendJsonRttiBases(output, capture.nativeRootShapeRttiBases);
        output.append(",\"native_root_shape_container_present\":");
        AppendJsonBool(output, capture.nativeRootShapeContainerPresent);
        appendType("native_root_shape_container_type",
                   capture.nativeRootShapeContainerType);
        output.append(",\"native_root_shape_container_vtable_rva\":");
        output.append(std::to_string(capture.nativeRootShapeContainerVtableRva));
        appendType("native_root_shape_container_vtable_match",
                   capture.nativeRootShapeContainerVtableMatch);
        output.append(",\"native_root_shape_container_offset\":");
        output.append(std::to_string(capture.nativeRootShapeContainerOffset));
        output.append(",\"native_root_shape_container_child_offset\":");
        output.append(std::to_string(capture.nativeRootShapeContainerChildOffset));
        output.append(",\"native_root_shape_child_present\":");
        AppendJsonBool(output, capture.nativeRootShapeChildPresent);
        output.append(",\"native_root_shape_child_runtime_type\":");
        output.append(std::to_string(capture.nativeRootShapeChildRuntimeType));
        output.append(",\"native_root_shape_child_vtable_rva\":");
        output.append(std::to_string(capture.nativeRootShapeChildVtableRva));
        appendType("native_root_shape_child_vtable_match",
                   capture.nativeRootShapeChildVtableMatch);
        output.append(",\"native_root_shape_child_user_data_present\":");
        AppendJsonBool(output, capture.nativeRootShapeChildUserDataPresent);
        output.append(",\"native_root_shape_child_user_data_vtable_rva\":");
        output.append(std::to_string(
            capture.nativeRootShapeChildUserDataVtableRva));
        appendType("native_root_shape_child_user_data_vtable_match",
                   capture.nativeRootShapeChildUserDataVtableMatch);
        output.append(
            ",\"native_root_shape_container_vtable_targets_complete\":");
        AppendJsonBool(
            output,
            capture.nativeRootShapeContainerVtableTargetsComplete);
        output.append(",\"native_root_shape_container_vtable_targets\":");
        AppendJsonVtableTargets(
            output,
            capture.nativeRootShapeContainerVtableTargets);
        output.append(",\"native_root_shape_container_vtable_digest\":");
        AppendJsonString(
            output,
            capture.nativeRootShapeContainerVtableDigest);
        output.append(",\"native_root_shape_code_ranges\":");
        AppendJsonCodeRanges(output, capture.nativeRootShapeCodeRanges);
        output.append(",\"collision_scene_object_matches\":");
        AppendJsonBool(output, capture.collisionSceneObjectMatches);
        output.append(",\"collision_owner_transforms_present\":");
        AppendJsonBool(output, capture.collisionOwnerTransformsPresent);
        output.append(",\"collision_owner_local_rotation_bits\":");
        AppendJsonBits(output, capture.collisionOwnerLocalRotationBits);
        output.append(",\"collision_owner_local_translation_bits\":");
        AppendJsonBits(output, capture.collisionOwnerLocalTranslationBits);
        output.append(",\"collision_owner_local_scale_bits\":");
        output.append(std::to_string(capture.collisionOwnerLocalScaleBits));
        output.append(",\"collision_owner_world_rotation_bits\":");
        AppendJsonBits(output, capture.collisionOwnerWorldRotationBits);
        output.append(",\"collision_owner_world_translation_bits\":");
        AppendJsonBits(output, capture.collisionOwnerWorldTranslationBits);
        output.append(",\"collision_owner_world_scale_bits\":");
        output.append(std::to_string(capture.collisionOwnerWorldScaleBits));
        output.append(",\"body_world_null\":");
        AppendJsonBool(output, capture.bodyWorldNull);
        output.append(",\"body_user_data_null\":");
        AppendJsonBool(output, capture.bodyUserDataNull);
        output.append(",\"native_rigid_vtable_matched\":");
        AppendJsonBool(output, capture.nativeRigidVtableMatched);
        output.append(",\"native_rigid_motion_transform_present\":");
        AppendJsonBool(output, capture.nativeRigidMotionTransformPresent);
        output.append(",\"native_rigid_motion_rotation_bits\":");
        AppendJsonBits(output, capture.nativeRigidMotionRotationBits);
        output.append(",\"native_rigid_motion_translation_bits\":");
        AppendJsonBits(output, capture.nativeRigidMotionTranslationBits);
        output.append(",\"native_rigid_motion_quaternions_present\":");
        AppendJsonBool(output, capture.nativeRigidMotionQuaternionsPresent);
        output.append(",\"native_rigid_motion_quaternion0_bits\":");
        AppendJsonBits(output, capture.nativeRigidMotionQuaternion0Bits);
        output.append(",\"native_rigid_motion_quaternion1_bits\":");
        AppendJsonBits(output, capture.nativeRigidMotionQuaternion1Bits);
        output.append(",\"native_rigid_motion_rotation_reset_present\":");
        AppendJsonBool(output, capture.nativeRigidMotionRotationResetPresent);
        output.append(",\"native_rigid_motion_identity_reset_rotation_bits\":");
        AppendJsonBits(
            output, capture.nativeRigidMotionIdentityResetRotationBits);
        output.append(",\"native_rigid_motion_identity_reset_quaternion0_bits\":");
        AppendJsonBits(
            output, capture.nativeRigidMotionIdentityResetQuaternion0Bits);
        output.append(",\"native_rigid_motion_identity_reset_quaternion1_bits\":");
        AppendJsonBits(
            output, capture.nativeRigidMotionIdentityResetQuaternion1Bits);
        output.append(",\"native_rigid_motion_restored_rotation_bits\":");
        AppendJsonBits(output, capture.nativeRigidMotionRestoredRotationBits);
        output.append(",\"native_rigid_motion_restored_quaternion0_bits\":");
        AppendJsonBits(
            output, capture.nativeRigidMotionRestoredQuaternion0Bits);
        output.append(",\"native_rigid_motion_restored_quaternion1_bits\":");
        AppendJsonBits(
            output, capture.nativeRigidMotionRestoredQuaternion1Bits);
        output.append(
            ",\"native_rigid_motion_set_rotation_experiment_present\":");
        AppendJsonBool(
            output,
            capture.nativeRigidMotionSetRotationExperimentPresent);
        output.append(
            ",\"native_rigid_motion_set_rotation_trace_discriminator_present\":");
        AppendJsonBool(
            output,
            capture.nativeRigidMotionSetRotationTraceDiscriminatorPresent);
        output.append(
            ",\"native_rigid_motion_set_rotation_trace_discriminator_observation_kind\":");
        AppendJsonString(
            output,
            capture.nativeRigidMotionSetRotationTraceDiscriminatorObservationKind);
        if (capture.nativeRigidMotionSetRotationM00DiscriminatorPresent) {
            output.append(
                ",\"native_rigid_motion_set_rotation_m00_discriminator_present\":");
            AppendJsonBool(
                output,
                capture.nativeRigidMotionSetRotationM00DiscriminatorPresent);
            output.append(
                ",\"native_rigid_motion_set_rotation_m00_discriminator_observation_kind\":");
            AppendJsonString(
                output,
                capture.nativeRigidMotionSetRotationM00DiscriminatorObservationKind);
        }
        if (capture.nativeRigidMotionSetRotationBranchTriadPresent) {
            output.append(
                ",\"native_rigid_motion_set_rotation_branch_triad_present\":");
            AppendJsonBool(
                output,
                capture.nativeRigidMotionSetRotationBranchTriadPresent);
            output.append(
                ",\"native_rigid_motion_set_rotation_branch_triad_role\":");
            AppendJsonString(
                output,
                capture.nativeRigidMotionSetRotationBranchTriadRole);
            output.append(
                ",\"native_rigid_motion_set_rotation_branch_triad_branch\":");
            AppendJsonString(
                output,
                capture.nativeRigidMotionSetRotationBranchTriadBranch);
            output.append(
                ",\"native_rigid_motion_set_rotation_branch_triad_observation_kind\":");
            AppendJsonString(
                output,
                capture.nativeRigidMotionSetRotationBranchTriadObservationKind);
            output.append(
                ",\"native_rigid_motion_set_rotation_branch_triad_matrix_bits\":");
            AppendJsonBits(
                output,
                capture.nativeRigidMotionSetRotationBranchTriadMatrixBits);
            output.append(",\"production_integration\":false");
        }
        output.append(
            ",\"native_rigid_motion_set_rotation_experiment_observation_kind\":");
        AppendJsonString(
            output,
            capture.nativeRigidMotionSetRotationExperimentObservationKind);
        output.append(
            ",\"native_rigid_motion_set_rotation_experiment_sample_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationExperimentSampleCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_experiment_original_matrix_bits\":");
        AppendJsonBits(
            output,
            capture.nativeRigidMotionSetRotationExperimentOriginalMatrixBits);
        output.append(
            ",\"native_rigid_motion_set_rotation_experiment_restored_matrix_bits\":");
        AppendJsonBits(
            output,
            capture.nativeRigidMotionSetRotationExperimentRestoredMatrixBits);
        output.append(
            ",\"native_rigid_motion_set_rotation_experiment_input_quaternion_bits\":");
        AppendJsonBits(
            output,
            capture.nativeRigidMotionSetRotationExperimentInputQuaternionBits);
        output.append(
            ",\"native_rigid_motion_set_rotation_experiment_output_matrix_bits\":");
        AppendJsonBits(
            output,
            capture.nativeRigidMotionSetRotationExperimentOutputMatrixBits);
        output.append(
            ",\"native_rigid_motion_set_rotation_experiment_output_translation_bits\":");
        AppendJsonBits(
            output,
            capture.nativeRigidMotionSetRotationExperimentOutputTranslationBits);
        output.append(
            ",\"native_rigid_motion_set_rotation_range_nonalias_present\":");
        AppendJsonBool(
            output,
            capture.nativeRigidMotionSetRotationRangeNonaliasPresent);
        output.append(
            ",\"native_rigid_motion_set_rotation_range_nonalias_observation_kind\":");
        AppendJsonString(
            output,
            capture.nativeRigidMotionSetRotationRangeNonaliasObservationKind);
        output.append(
            ",\"native_rigid_motion_set_rotation_range_nonalias_sample_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationRangeNonaliasSampleCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_range_nonalias_source_range_bytes\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationRangeNonaliasSourceRangeBytes));
        output.append(
            ",\"native_rigid_motion_set_rotation_range_nonalias_destination_range_bytes\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationRangeNonaliasDestinationRangeBytes));
        output.append(
            ",\"native_rigid_motion_set_rotation_range_nonalias_pre_accepted_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationRangeNonaliasPreAcceptedCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_range_nonalias_post_accepted_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationRangeNonaliasPostAcceptedCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_range_nonalias_overlap_reject_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationRangeNonaliasOverlapRejectCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_range_nonalias_overflow_reject_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationRangeNonaliasOverflowRejectCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_range_nonalias_refusal_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationRangeNonaliasRefusalCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_constant_operands_present\":");
        AppendJsonBool(
            output,
            capture.nativeRigidMotionSetRotationConstantOperandsPresent);
        output.append(
            ",\"native_rigid_motion_set_rotation_constant_operands_observation_kind\":");
        AppendJsonString(
            output,
            capture.nativeRigidMotionSetRotationConstantOperandsObservationKind);
        output.append(
            ",\"native_rigid_motion_set_rotation_constant_operands_section_kind\":");
        AppendJsonString(
            output,
            capture.nativeRigidMotionSetRotationConstantOperandsSectionKind);
        output.append(
            ",\"native_rigid_motion_set_rotation_constant_operand_rvas\":");
        AppendJsonU64(
            output,
            capture.nativeRigidMotionSetRotationConstantOperandRvas);
        output.append(
            ",\"native_rigid_motion_set_rotation_constant_operand_digests\":[");
        for (std::size_t index = 0u;
             index < capture.nativeRigidMotionSetRotationConstantOperandDigests.size();
             ++index) {
            if (index != 0u) {
                output.push_back(',');
            }
            AppendJsonString(
                output,
                capture.nativeRigidMotionSetRotationConstantOperandDigests[index]);
        }
        output.push_back(']');
        output.append(
            ",\"native_rigid_motion_set_rotation_constant_operand_bits\":");
        AppendJsonBits(
            output,
            capture.nativeRigidMotionSetRotationConstantOperandBits);
        output.append(
            ",\"native_rigid_motion_set_rotation_mxcsr_present\":");
        AppendJsonBool(
            output,
            capture.nativeRigidMotionSetRotationMxcsrPresent);
        output.append(
            ",\"native_rigid_motion_set_rotation_mxcsr_observation_kind\":");
        AppendJsonString(
            output,
            capture.nativeRigidMotionSetRotationMxcsrObservationKind);
        output.append(
            ",\"native_rigid_motion_set_rotation_mxcsr_boundary_pre\":");
        AppendJsonBits(
            output,
            capture.nativeRigidMotionSetRotationMxcsrBoundaryPre);
        output.append(
            ",\"native_rigid_motion_set_rotation_mxcsr_boundary_post\":");
        AppendJsonBits(
            output,
            capture.nativeRigidMotionSetRotationMxcsrBoundaryPost);
        output.append(
            ",\"native_rigid_motion_set_rotation_mxcsr_identity_reset_pre\":");
        AppendJsonBits(
            output,
            capture.nativeRigidMotionSetRotationMxcsrIdentityResetPre);
        output.append(
            ",\"native_rigid_motion_set_rotation_mxcsr_identity_reset_post\":");
        AppendJsonBits(
            output,
            capture.nativeRigidMotionSetRotationMxcsrIdentityResetPost);
        output.append(
            ",\"native_rigid_motion_set_rotation_mxcsr_sample_pre\":");
        AppendJsonBits(
            output,
            capture.nativeRigidMotionSetRotationMxcsrSamplePre);
        output.append(
            ",\"native_rigid_motion_set_rotation_mxcsr_sample_post\":");
        AppendJsonBits(
            output,
            capture.nativeRigidMotionSetRotationMxcsrSamplePost);
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_present\":");
        AppendJsonBool(
            output,
            capture.nativeRigidMotionSetRotationAbiObserverPresent);
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_observation_kind\":");
        AppendJsonString(
            output,
            capture.nativeRigidMotionSetRotationAbiObserverObservationKind);
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_sample_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationAbiObserverSampleCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_entry_accepted_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationAbiObserverEntryAcceptedCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_post_accepted_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationAbiObserverPostAcceptedCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_return_mismatch_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationAbiObserverReturnMismatchCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_return_unreadable_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationAbiObserverReturnUnreadableCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_reentrant_reject_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationAbiObserverReentrantRejectCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_thread_reject_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationAbiObserverThreadRejectCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_overflow_reject_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationAbiObserverOverflowRejectCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_entry_site_rva\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationAbiObserverEntrySiteRva));
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_post_site_rva\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationAbiObserverPostSiteRva));
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_expected_return_rva\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationAbiObserverExpectedReturnRva));
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_entry_rip_rvas\":");
        AppendJsonU64(output, capture.nativeRigidMotionSetRotationAbiObserverEntryRipRvas);
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_post_rip_rvas\":");
        AppendJsonU64(output, capture.nativeRigidMotionSetRotationAbiObserverPostRipRvas);
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_entry_return_rvas\":");
        AppendJsonU64(output, capture.nativeRigidMotionSetRotationAbiObserverEntryReturnRvas);
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_entry_mxcsr\":");
        AppendJsonBits(output, capture.nativeRigidMotionSetRotationAbiObserverEntryMxcsr);
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_post_mxcsr\":");
        AppendJsonBits(output, capture.nativeRigidMotionSetRotationAbiObserverPostMxcsr);
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_entry_gpr_roles\":");
        AppendJsonU8(output, capture.nativeRigidMotionSetRotationAbiObserverEntryGprRoles);
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_post_gpr_roles\":");
        AppendJsonU8(output, capture.nativeRigidMotionSetRotationAbiObserverPostGprRoles);
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_entry_xmm_bits\":");
        AppendJsonBits(output, capture.nativeRigidMotionSetRotationAbiObserverEntryXmmBits);
        output.append(
            ",\"native_rigid_motion_set_rotation_abi_observer_post_xmm_bits\":");
        AppendJsonBits(output, capture.nativeRigidMotionSetRotationAbiObserverPostXmmBits);
        output.append(",\"native_rigid_motion_set_rotation_target_present\":");
        AppendJsonBool(
            output,
            capture.nativeRigidMotionSetRotationTargetPresent);
        output.append(",\"native_rigid_motion_set_rotation_slot_rva\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationSlotRva));
        output.append(",\"native_rigid_motion_set_rotation_resolved_rva\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationResolvedRva));
        output.append(",\"native_rigid_motion_set_rotation_direct_jump_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationDirectJumpCount));
        output.append(",\"native_rigid_motion_set_rotation_direct_jump_rvas\":");
        output.push_back('[');
        for (std::size_t index = 0u;
             index < capture.nativeRigidMotionSetRotationDirectJumpRvas.size();
             ++index) {
            if (index != 0u) {
                output.push_back(',');
            }
            output.append(std::to_string(
                capture.nativeRigidMotionSetRotationDirectJumpRvas[index]));
        }
        output.push_back(']');
        output.append(
            ",\"native_rigid_motion_set_rotation_quaternion_helper_present\":");
        AppendJsonBool(
            output,
            capture.nativeRigidMotionSetRotationQuaternionHelperPresent);
        output.append(
            ",\"native_rigid_motion_set_rotation_quaternion_helper_rva\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationQuaternionHelperRva));
        output.append(
            ",\"native_rigid_motion_set_rotation_quaternion_helper_call_rva\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationQuaternionHelperCallRva));
        output.append(
            ",\"native_rigid_motion_set_rotation_quaternion_helper_closure_count\":");
        output.append(std::to_string(
            capture.nativeRigidMotionSetRotationQuaternionHelperClosureCount));
        output.append(
            ",\"native_rigid_motion_set_rotation_quaternion_helper_closure_rvas\":[");
        for (std::size_t index = 0u;
             index < capture.nativeRigidMotionSetRotationQuaternionHelperClosureRvas.size();
             ++index) {
            if (index != 0u) {
                output.push_back(',');
            }
            output.append(std::to_string(
                capture.nativeRigidMotionSetRotationQuaternionHelperClosureRvas[index]));
        }
        output.push_back(']');
        output.append(",\"native_root_shape_present\":");
        AppendJsonBool(output, capture.nativeRootShapePresent);
        output.append(",\"native_root_shape_runtime_type\":");
        output.append(std::to_string(capture.nativeRootShapeRuntimeType));
        output.append(",\"native_capsule_fields_present\":");
        AppendJsonBool(output, capture.nativeCapsuleFieldsPresent);
        output.append(",\"native_capsule_radius_bits\":");
        output.append(std::to_string(capture.nativeCapsuleRadiusBits));
        output.append(",\"native_capsule_vertex_a_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleVertexABits);
        output.append(",\"native_capsule_vertex_b_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleVertexBBits);
        output.append(",\"native_capsule_aabbs_present\":");
        AppendJsonBool(output, capture.nativeCapsuleAabbsPresent);
        output.append(",\"native_capsule_aabb_tolerance_bits\":");
        output.append(std::to_string(capture.nativeCapsuleAabbToleranceBits));
        output.append(",\"native_capsule_identity_aabb_min_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleIdentityAabbMinBits);
        output.append(",\"native_capsule_identity_aabb_max_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleIdentityAabbMaxBits);
        output.append(",\"native_capsule_motion_aabb_min_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleMotionAabbMinBits);
        output.append(",\"native_capsule_motion_aabb_max_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleMotionAabbMaxBits);
        output.append(",\"native_capsule_distinguishing_aabb_present\":");
        AppendJsonBool(
            output, capture.nativeCapsuleDistinguishingAabbPresent);
        output.append(",\"native_capsule_distinguishing_rotation_bits\":");
        AppendJsonBits(
            output, capture.nativeCapsuleDistinguishingRotationBits);
        output.append(",\"native_capsule_distinguishing_translation_bits\":");
        AppendJsonBits(
            output, capture.nativeCapsuleDistinguishingTranslationBits);
        output.append(",\"native_capsule_distinguishing_aabb_min_bits\":");
        AppendJsonBits(
            output, capture.nativeCapsuleDistinguishingAabbMinBits);
        output.append(",\"native_capsule_distinguishing_aabb_max_bits\":");
        AppendJsonBits(
            output, capture.nativeCapsuleDistinguishingAabbMaxBits);
        output.append(",\"native_capsule_rays_present\":");
        AppendJsonBool(output, capture.nativeCapsuleRaysPresent);
        output.append(",\"native_capsule_ray_from_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleRayFromBits);
        output.append(",\"native_capsule_ray_to_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleRayToBits);
        output.append(",\"native_capsule_ray_initial_fraction_bits\":");
        AppendJsonBits(
            output, capture.nativeCapsuleRayInitialFractionBits);
        output.append(",\"native_capsule_ray_hit_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleRayHitBits);
        output.append(",\"native_capsule_ray_normal_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleRayNormalBits);
        output.append(",\"native_capsule_ray_fraction_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleRayFractionBits);
        output.append(",\"native_capsule_ray_extra_info_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleRayExtraInfoBits);
        output.append(",\"native_capsule_ray_shape_key_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleRayShapeKeyBits);
        output.append(",\"native_capsule_ray_hierarchy_key_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleRayHierarchyKeyBits);
        output.append(",\"native_capsule_ray_hierarchy_index_bits\":");
        AppendJsonBits(output, capture.nativeCapsuleRayHierarchyIndexBits);
        output.append(",\"native_world_scale_bits\":");
        output.append(std::to_string(capture.nativeWorldScaleBits));
        output.append(",\"native_world_scale_inverse_bits\":");
        output.append(std::to_string(capture.nativeWorldScaleInverseBits));
        output.append(",\"mopp_child_present\":");
        AppendJsonBool(output, capture.moppChildPresent);
        output.append(",\"compressed_wrapper_present\":");
        AppendJsonBool(output, capture.compressedWrapperPresent);
        output.append(",\"compressed_data_present\":");
        AppendJsonBool(output, capture.compressedDataPresent);
        output.append(",\"collision_flags\":");
        output.append(std::to_string(capture.collisionFlags));
        output.append(",\"mopp_data_bytes\":");
        output.append(std::to_string(capture.moppDataBytes));
        output.append(",\"mopp_digest\":");
        AppendJsonString(output, capture.moppDigest);
        output.append(",\"mopp_code_info\":");
        AppendJsonBits(output, capture.moppCodeInfo);
        output.push_back(',');
        AppendJsonArraySummary(output, "materials32", capture.materials32);
        output.push_back(',');
        AppendJsonArraySummary(output, "materials16", capture.materials16);
        output.push_back(',');
        AppendJsonArraySummary(output, "materials8", capture.materials8);
        output.push_back(',');
        AppendJsonArraySummary(output, "transforms", capture.transforms);
        output.push_back(',');
        AppendJsonArraySummary(output, "big_vertices", capture.bigVertices);
        output.push_back(',');
        AppendJsonArraySummary(output, "big_triangles", capture.bigTriangles);
        output.push_back(',');
        AppendJsonArraySummary(output, "chunks", capture.chunks);
        output.push_back(',');
        AppendJsonArraySummary(output, "convex_pieces", capture.convexPieces);
        output.append(",\"transform_values\":[");
        for (std::size_t index = 0u; index < capture.transformValues.size(); ++index) {
            if (index != 0u) output.push_back(',');
            const auto& value = capture.transformValues[index];
            output.append("{\"translation\":");
            AppendJsonBits(output, value.translation);
            output.append(",\"rotation\":");
            AppendJsonBits(output, value.rotation);
            output.append(",\"scale\":");
            AppendJsonBits(output, value.scale);
            output.push_back('}');
        }
        output.append("],\"chunk_values\":[");
        for (std::size_t index = 0u; index < capture.chunkValues.size(); ++index) {
            if (index != 0u) output.push_back(',');
            const auto& value = capture.chunkValues[index];
            output.append("{\"transform_index\":");
            output.append(std::to_string(value.transformIndex));
            output.append(",\"material_info\":");
            output.append(std::to_string(value.materialInfo));
            output.push_back('}');
        }
        output.append("],\"semantic_digest\":");
        AppendJsonString(output, SemanticDigest(capture));
        output.append(",\"diagnostic_digest\":");
        AppendJsonString(output, DiagnosticDigest(capture));
        output.append(",\"native_root_shape_identity_error\":");
        AppendJsonString(output, capture.nativeRootShapeIdentityError);
        output.append(",\"error\":");
        AppendJsonString(output, capture.error);
        output.push_back('}');
        return output;
    }
}
