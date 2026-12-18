#include "NestedLandTextureContentProvenance.h"

#include <algorithm>

namespace grass_oracle
{
    std::optional<std::string_view> BoundedRuntimeContent(
        const char* data,
        std::size_t maximum) noexcept
    {
        if (!data || maximum == 0u) {
            return std::nullopt;
        }
        for (std::size_t length = 0u; length < maximum; ++length) {
            if (data[length] == '\0') {
                return std::string_view(data, length);
            }
        }
        return std::nullopt;
    }

    NestedContentResult ClassifyNestedLandTextureContent(
        std::string_view observed,
        const std::array<std::string_view, 3u>& expected) noexcept
    {
        if (std::any_of(expected.begin(), expected.end(), [](auto value) {
                return value.empty() || value.find('\0') != std::string_view::npos;
            }) || expected[0] == expected[1] || expected[0] == expected[2] ||
            expected[1] == expected[2] || observed.find('\0') != std::string_view::npos) {
            return { NestedContentRelation::kInvalid, kNestedContentInvalidFailure };
        }
        if (observed.empty()) {
            return { NestedContentRelation::kEmpty, kNestedContentEmptyFailure };
        }
        for (std::size_t index = 0u; index < expected.size(); ++index) {
            // string_view equality is length-sensitive and byte-sensitive.
            if (observed == expected[index]) {
                return { static_cast<NestedContentRelation>(index), {} };
            }
        }
        return { NestedContentRelation::kOther, kNestedContentOtherFailure };
    }
}
