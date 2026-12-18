#include "NestedLandTextureProvenance.h"

namespace grass_oracle
{
    NestedProvenanceResult ClassifyNestedLandTextureProvenance(
        NestedPointerRelation pointer,
        std::uint32_t nestedFormId,
        const std::array<std::uint32_t, 3u>& fixtureFormIds,
        NestedSourceRelation source) noexcept
    {
        if (fixtureFormIds[0] == 0u || fixtureFormIds[1] == 0u ||
            fixtureFormIds[2] == 0u || fixtureFormIds[0] == fixtureFormIds[1] ||
            fixtureFormIds[0] == fixtureFormIds[2] ||
            fixtureFormIds[1] == fixtureFormIds[2]) {
            return { pointer, NestedIdRelation::kZeroFormId, source,
                kNestedInvariantFailure };
        }

        NestedIdRelation id = NestedIdRelation::kOtherNonzeroFormId;
        if (nestedFormId == 0u) {
            id = NestedIdRelation::kZeroFormId;
        } else if (nestedFormId == fixtureFormIds[0]) {
            id = NestedIdRelation::kEqualsT0FormId;
        } else if (nestedFormId == fixtureFormIds[1]) {
            id = NestedIdRelation::kEqualsT1FormId;
        } else if (nestedFormId == fixtureFormIds[2]) {
            id = NestedIdRelation::kEqualsT2FormId;
        }

        const auto pointerIndex = static_cast<std::size_t>(pointer);
        if (pointerIndex < 3u) {
            const auto expectedId = static_cast<NestedIdRelation>(pointerIndex);
            if (id != expectedId || source != NestedSourceRelation::kSingleFixtureSource) {
                return { pointer, id, source, kNestedInvariantFailure };
            }
        }
        return { pointer, id, source, {} };
    }
}
