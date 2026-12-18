#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace grass_oracle
{
    enum class NestedPointerRelation : std::uint8_t
    {
        kT0,
        kT1,
        kT2,
        kOther,
    };

    enum class NestedIdRelation : std::uint8_t
    {
        kEqualsT0FormId,
        kEqualsT1FormId,
        kEqualsT2FormId,
        kZeroFormId,
        kOtherNonzeroFormId,
    };

    enum class NestedSourceRelation : std::uint8_t
    {
        kNoOrEmptySource,
        kSingleFixtureSource,
        kSingleNonfixtureSource,
        kMultipleSources,
    };

    struct NestedProvenanceResult
    {
        NestedPointerRelation pointer{ NestedPointerRelation::kOther };
        NestedIdRelation id{ NestedIdRelation::kZeroFormId };
        NestedSourceRelation source{ NestedSourceRelation::kNoOrEmptySource };
        std::string_view failure{};
    };

    constexpr std::string_view NestedPointerRelationName(
        NestedPointerRelation value) noexcept
    {
        switch (value) {
        case NestedPointerRelation::kT0: return "T0";
        case NestedPointerRelation::kT1: return "T1";
        case NestedPointerRelation::kT2: return "T2";
        case NestedPointerRelation::kOther: return "other";
        }
        return {};
    }

    constexpr std::string_view NestedIdRelationName(
        NestedIdRelation value) noexcept
    {
        switch (value) {
        case NestedIdRelation::kEqualsT0FormId: return "equals-T0-form-id";
        case NestedIdRelation::kEqualsT1FormId: return "equals-T1-form-id";
        case NestedIdRelation::kEqualsT2FormId: return "equals-T2-form-id";
        case NestedIdRelation::kZeroFormId: return "zero-form-id";
        case NestedIdRelation::kOtherNonzeroFormId: return "other-nonzero-form-id";
        }
        return {};
    }

    constexpr std::string_view NestedSourceRelationName(
        NestedSourceRelation value) noexcept
    {
        switch (value) {
        case NestedSourceRelation::kNoOrEmptySource: return "no-or-empty-source";
        case NestedSourceRelation::kSingleFixtureSource: return "single-fixture-source";
        case NestedSourceRelation::kSingleNonfixtureSource: return "single-nonfixture-source";
        case NestedSourceRelation::kMultipleSources: return "multiple-sources";
        }
        return {};
    }

    // TESFileArray may exist with one null entry while a form has no usable
    // source.  Keep that case distinct from a one-entry nonfixture source;
    // the native probe and the executable helper tests use this same rule.
    constexpr NestedSourceRelation ClassifyNestedSourceRelation(
        bool arrayPresent,
        std::size_t sourceCount,
        bool firstSourceIsFixture,
        bool firstSourcePresent) noexcept
    {
        if (!arrayPresent || sourceCount == 0u ||
            (sourceCount == 1u && !firstSourcePresent)) {
            return NestedSourceRelation::kNoOrEmptySource;
        }
        if (sourceCount != 1u) {
            return NestedSourceRelation::kMultipleSources;
        }
        return firstSourceIsFixture ?
            NestedSourceRelation::kSingleFixtureSource :
            NestedSourceRelation::kSingleNonfixtureSource;
    }

    constexpr std::string_view kNestedInvariantFailure =
        "unexpected-texture-provenance-nested-invariant-refused";

    NestedProvenanceResult ClassifyNestedLandTextureProvenance(
        NestedPointerRelation pointer,
        std::uint32_t nestedFormId,
        const std::array<std::uint32_t, 3u>& fixtureFormIds,
        NestedSourceRelation source) noexcept;
}
