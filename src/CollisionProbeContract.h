#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace grass_oracle::collision_probe
{
    inline constexpr std::size_t kMaximumModelPathBytes = 512u;
    inline constexpr std::size_t kMaximumSceneObjects = 4096u;
    inline constexpr std::size_t kMaximumSceneDepth = 128u;
    inline constexpr std::size_t kMaximumArrayElements = 1u << 20u;
    inline constexpr std::size_t kMaximumArrayBytes = 64u * 1024u * 1024u;
    inline constexpr std::size_t kMaximumMoppBytes = 16u * 1024u * 1024u;

    enum class CaptureStatus : std::uint8_t
    {
        ready,
        invalidInput,
        demandError,
        unsupportedType,
        unreadable,
        truncated,
        mutation,
    };

    struct ModelPathResult
    {
        bool valid{};
        std::string normalized;
        std::string error;
    };

    [[nodiscard]] ModelPathResult NormalizeModelPath(std::string_view path);

    struct ArraySummary
    {
        std::uint32_t count{};
        std::uint32_t capacity{};
        std::string digest;
    };

    struct TransformSummary
    {
        std::array<std::uint32_t, 4> translation{};
        std::array<std::uint32_t, 4> rotation{};
        std::array<std::uint32_t, 4> scale{};

        [[nodiscard]] friend bool operator==(
            const TransformSummary&,
            const TransformSummary&) = default;
    };

    struct ChunkSummary
    {
        std::uint16_t transformIndex{};
        std::uint32_t materialInfo{};

        [[nodiscard]] friend bool operator==(
            const ChunkSummary&,
            const ChunkSummary&) = default;
    };

    struct CaptureRecord
    {
        CaptureStatus status{ CaptureStatus::invalidInput };
        std::string modelPath;
        std::uint32_t demandError{};
        bool rootPresent{};
        bool rootParentNull{};
        bool rootUserDataNull{};
        std::uint32_t sceneObjectCount{};
        std::uint32_t maximumDepth{};
        std::uint32_t collisionOwnerCount{};
        std::string collisionObjectType;
        std::string bodyType;
        std::string nativeRigidType;
        std::string nativeRootShapeType;
        std::string moppType;
        std::string compressedShapeType;
        bool collisionSceneObjectMatches{};
        bool bodyWorldNull{};
        bool bodyUserDataNull{};
        bool nativeRigidVtableMatched{};
        bool nativeRootShapePresent{};
        std::uint32_t nativeRootShapeRuntimeType{};
        bool moppChildPresent{};
        bool compressedWrapperPresent{};
        bool compressedDataPresent{};
        std::uint32_t collisionFlags{};
        std::uint32_t moppDataBytes{};
        std::string moppDigest;
        std::array<std::uint32_t, 4> moppCodeInfo{};
        ArraySummary materials32;
        ArraySummary materials16;
        ArraySummary materials8;
        ArraySummary transforms;
        ArraySummary bigVertices;
        ArraySummary bigTriangles;
        ArraySummary chunks;
        ArraySummary convexPieces;
        std::vector<TransformSummary> transformValues;
        std::vector<ChunkSummary> chunkValues;
        std::string error;
    };

    struct CaptureValidationResult
    {
        bool valid{};
        std::string error;
    };

    [[nodiscard]] CaptureValidationResult ValidateCapture(
        const CaptureRecord& capture);

    [[nodiscard]] std::string CaptureStatusName(CaptureStatus status);

    // The digest excludes modelPath and error so repeated captures can be
    // compared as normalized semantic records without ASLR-dependent data.
    [[nodiscard]] std::string SemanticDigest(const CaptureRecord& capture);

    // A bounded diagnostic digest is available for incomplete captures too;
    // it is evidence of repeatability, not a claim that the chain is ready.
    [[nodiscard]] std::string DiagnosticDigest(const CaptureRecord& capture);

    [[nodiscard]] bool SemanticallyEqual(
        const CaptureRecord& left,
        const CaptureRecord& right);

    // Produces one bounded private NDJSON record. It intentionally contains
    // hashes, counts, and fixed-width field bits, never native addresses or
    // opaque MOPP bytes.
    [[nodiscard]] std::string ToJson(const CaptureRecord& capture);

    [[nodiscard]] std::string Sha256Hex(std::span<const std::byte> bytes);
}
