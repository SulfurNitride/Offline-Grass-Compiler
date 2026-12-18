#include "NestedLandTextureProvenance.h"

#include <array>
#include <cstdlib>
#include <iostream>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }
}

int main()
{
    constexpr std::array<std::uint32_t, 3u> ids{ 0x804u, 0x805u, 0x806u };
    constexpr std::array pointers{
        grass_oracle::NestedPointerRelation::kT0,
        grass_oracle::NestedPointerRelation::kT1,
        grass_oracle::NestedPointerRelation::kT2,
    };
    constexpr std::array expectedIds{
        grass_oracle::NestedIdRelation::kEqualsT0FormId,
        grass_oracle::NestedIdRelation::kEqualsT1FormId,
        grass_oracle::NestedIdRelation::kEqualsT2FormId,
    };
    for (std::size_t index = 0u; index < pointers.size(); ++index) {
        const auto result = grass_oracle::ClassifyNestedLandTextureProvenance(
            pointers[index], ids[index], ids,
            grass_oracle::NestedSourceRelation::kSingleFixtureSource);
        Require(result.id == expectedIds[index], "controlled ID relation");
        Require(result.source == grass_oracle::NestedSourceRelation::kSingleFixtureSource,
            "controlled source relation");
        Require(result.failure.empty(), "controlled pointer is accepted");
    }

    constexpr std::array sources{
        grass_oracle::NestedSourceRelation::kNoOrEmptySource,
        grass_oracle::NestedSourceRelation::kSingleFixtureSource,
        grass_oracle::NestedSourceRelation::kSingleNonfixtureSource,
        grass_oracle::NestedSourceRelation::kMultipleSources,
    };
    Require(grass_oracle::ClassifyNestedSourceRelation(
                false, 0u, false, false) ==
                grass_oracle::NestedSourceRelation::kNoOrEmptySource,
        "absent source array is empty");
    Require(grass_oracle::ClassifyNestedSourceRelation(
                true, 0u, false, false) ==
                grass_oracle::NestedSourceRelation::kNoOrEmptySource,
        "empty source array is empty");
    Require(grass_oracle::ClassifyNestedSourceRelation(
                true, 1u, false, false) ==
                grass_oracle::NestedSourceRelation::kNoOrEmptySource,
        "one-entry null source is empty");
    Require(grass_oracle::ClassifyNestedSourceRelation(
                true, 1u, true, true) ==
                grass_oracle::NestedSourceRelation::kSingleFixtureSource,
        "one-entry fixture source is owned");
    Require(grass_oracle::ClassifyNestedSourceRelation(
                true, 1u, false, true) ==
                grass_oracle::NestedSourceRelation::kSingleNonfixtureSource,
        "one-entry nonfixture source is categorized");
    Require(grass_oracle::ClassifyNestedSourceRelation(
                true, 2u, false, false) ==
                grass_oracle::NestedSourceRelation::kMultipleSources,
        "multiple sources are categorized");
    constexpr std::array nestedIds{ 0u, ids[0], ids[1], ids[2], 0x999u };
    constexpr std::array expectedNestedRelations{
        grass_oracle::NestedIdRelation::kZeroFormId,
        grass_oracle::NestedIdRelation::kEqualsT0FormId,
        grass_oracle::NestedIdRelation::kEqualsT1FormId,
        grass_oracle::NestedIdRelation::kEqualsT2FormId,
        grass_oracle::NestedIdRelation::kOtherNonzeroFormId,
    };
    for (std::size_t idIndex = 0u; idIndex < nestedIds.size(); ++idIndex) {
        for (const auto source : sources) {
            const auto result = grass_oracle::ClassifyNestedLandTextureProvenance(
                grass_oracle::NestedPointerRelation::kOther,
                nestedIds[idIndex], ids, source);
            Require(result.pointer == grass_oracle::NestedPointerRelation::kOther,
                "other pointer relation");
            Require(result.id == expectedNestedRelations[idIndex],
                "every nested ID relation");
            Require(result.source == source, "all source categories represented");
            Require(result.failure.empty(), "other pointer categories are representable");
        }
    }
    const auto contradiction = grass_oracle::ClassifyNestedLandTextureProvenance(
        grass_oracle::NestedPointerRelation::kT1, ids[0], ids,
        grass_oracle::NestedSourceRelation::kSingleFixtureSource);
    Require(contradiction.failure == grass_oracle::kNestedInvariantFailure,
        "pointer and ID contradiction is refused");
    const auto missingOwner = grass_oracle::ClassifyNestedLandTextureProvenance(
        grass_oracle::NestedPointerRelation::kT0, ids[0], ids,
        grass_oracle::NestedSourceRelation::kNoOrEmptySource);
    Require(missingOwner.failure == grass_oracle::kNestedInvariantFailure,
        "controlled pointer without fixture owner is refused");
    const auto badIds = grass_oracle::ClassifyNestedLandTextureProvenance(
        grass_oracle::NestedPointerRelation::kOther, 0u,
        std::array<std::uint32_t, 3u>{ 0u, 0x805u, 0x806u },
        grass_oracle::NestedSourceRelation::kNoOrEmptySource);
    Require(badIds.failure == grass_oracle::kNestedInvariantFailure,
        "invalid fixture IDs are refused");

    Require(grass_oracle::NestedPointerRelationName(
                 grass_oracle::NestedPointerRelation::kT0) == "T0",
        "pointer name");
    Require(grass_oracle::NestedIdRelationName(
                 grass_oracle::NestedIdRelation::kZeroFormId) == "zero-form-id",
        "ID name");
    Require(grass_oracle::NestedSourceRelationName(
                 grass_oracle::NestedSourceRelation::kMultipleSources) == "multiple-sources",
        "source name");
    std::cout << "NestedLandTextureProvenanceTests: all cases passed\n";
}
