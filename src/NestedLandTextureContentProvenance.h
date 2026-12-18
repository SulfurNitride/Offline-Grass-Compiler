#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

namespace grass_oracle
{
    enum class NestedContentRelation : unsigned char
    {
        kK0,
        kK1,
        kK2,
        kEmpty,
        kOther,
        kInvalid,
    };

    struct NestedContentResult
    {
        NestedContentRelation relation{ NestedContentRelation::kInvalid };
        std::string_view failure{};
    };

    constexpr std::string_view NestedContentRelationName(
        NestedContentRelation value) noexcept
    {
        switch (value) {
        case NestedContentRelation::kK0: return "K0-content";
        case NestedContentRelation::kK1: return "K1-content";
        case NestedContentRelation::kK2: return "K2-content";
        case NestedContentRelation::kEmpty: return "empty-content";
        case NestedContentRelation::kOther: return "other-content";
        case NestedContentRelation::kInvalid: return "invalid-content";
        }
        return {};
    }

    constexpr std::string_view kNestedContentEmptyFailure =
        "unexpected-texture-provenance-anonymous-content-empty-refused";
    constexpr std::string_view kNestedContentOtherFailure =
        "unexpected-texture-provenance-anonymous-content-other-refused";
    constexpr std::string_view kNestedContentInvalidFailure =
        "unexpected-texture-provenance-anonymous-content-invalid-refused";

    // This adapter is intentionally independent of BSFixedString's
    // heterogeneous operator (which is case-insensitive in the pinned
    // CommonLib header).  It returns no view for a null, unterminated, or
    // overlong runtime string.  The native caller invokes it only on a typed
    // TESTexture slot; no pointer or raw string is serialized.
    std::optional<std::string_view> BoundedRuntimeContent(
        const char* data,
        std::size_t maximum) noexcept;

    NestedContentResult ClassifyNestedLandTextureContent(
        std::string_view observed,
        const std::array<std::string_view, 3u>& expected) noexcept;
}
