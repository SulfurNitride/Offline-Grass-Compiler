#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    inline constexpr std::uint32_t kSolitudeWorldspaceFormId = 0x00037EDF;
    inline constexpr std::uint32_t kLargeReferenceRuntimeSchema = 1u;
    inline constexpr std::string_view kLargeReferenceCapturePhase =
        "kDataLoaded-read-only-before-cell-attachment";

    struct RuntimeLargeReferenceCell
    {
        std::int16_t x{};
        std::int16_t y{};

        [[nodiscard]] friend bool operator==(
            const RuntimeLargeReferenceCell& left,
            const RuntimeLargeReferenceCell& right) noexcept
        {
            return left.x == right.x && left.y == right.y;
        }

        [[nodiscard]] friend bool operator!=(
            const RuntimeLargeReferenceCell& left,
            const RuntimeLargeReferenceCell& right) noexcept
        {
            return !(left == right);
        }

        [[nodiscard]] friend bool operator<(
            const RuntimeLargeReferenceCell& left,
            const RuntimeLargeReferenceCell& right) noexcept
        {
            return left.x != right.x ? left.x < right.x : left.y < right.y;
        }
    };

    struct RuntimeFullMapBucket
    {
        RuntimeLargeReferenceCell cell;
        std::vector<std::uint32_t> formIds;
        std::size_t iteration{};
        bool readable{ true };
    };

    struct RuntimeReverseMapEntry
    {
        std::uint32_t formId{};
        RuntimeLargeReferenceCell containingCell;
        std::size_t iteration{};
        bool readable{ true };
    };

    struct RuntimeFilteredMapBucket
    {
        RuntimeLargeReferenceCell cell;
        std::vector<std::uint32_t> formIds;
        std::size_t iteration{};
        bool readable{ true };
    };

    struct RuntimeLargeReferenceMaps
    {
        std::vector<RuntimeFullMapBucket> full;
        std::vector<RuntimeReverseMapEntry> reverse;
        std::vector<RuntimeFilteredMapBucket> filtered;
    };

    struct RuntimeLargeReferenceCaptureInput
    {
        std::string runtime;
        std::string executableSha256;
        std::string addressLibrarySha256;
        std::string pluginSha256;
        std::string caseId;
        std::uint32_t worldspaceFormId{};
        RuntimeLargeReferenceMaps maps;
    };

    struct RuntimeLargeReferenceCaptureLimits
    {
        std::size_t maximumFullBuckets{ 8192u };
        std::size_t maximumReverseEntries{ 65536u };
        std::size_t maximumFilteredBuckets{ 8192u };
        std::size_t maximumFormIds{ 262144u };
        std::size_t maximumJsonBytes{ 16u * 1024u * 1024u };
    };

    enum class RuntimeLargeReferenceCaptureStatus : std::uint8_t
    {
        ready,
        identityMismatch,
        malformed,
        unreadable,
        resourceLimit,
        allocationFailure,
    };

    struct RuntimeLargeReferenceCaptureResult
    {
        RuntimeLargeReferenceCaptureStatus status{
            RuntimeLargeReferenceCaptureStatus::allocationFailure };
        std::string json;
        std::size_t itemIndex{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == RuntimeLargeReferenceCaptureStatus::ready;
        }
    };

    [[nodiscard]] RuntimeLargeReferenceCaptureResult
        SerializeLargeReferenceRuntimeCapture(
            const RuntimeLargeReferenceCaptureInput& input,
            std::string_view expectedRuntime,
            std::uint32_t expectedWorldspace,
            const RuntimeLargeReferenceCaptureLimits& limits = {});
}
