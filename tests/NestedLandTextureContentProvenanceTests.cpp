#include "NestedLandTextureContentProvenance.h"

#include <array>
#include <cassert>
#include <string>
#include <string_view>

int main()
{
    using namespace grass_oracle;
    constexpr std::array<std::string_view, 3u> expected{
        R"(textures\ogc\land_v7_k0.dds)",
        R"(textures\ogc\land_v7_k1.dds)",
        R"(textures\ogc\land_v7_k2.dds)" };
    for (std::size_t index = 0u; index < expected.size(); ++index) {
        const auto result = ClassifyNestedLandTextureContent(expected[index], expected);
        assert(result.relation == static_cast<NestedContentRelation>(index));
        assert(result.failure.empty());
    }
    assert(ClassifyNestedLandTextureContent({}, expected).relation == NestedContentRelation::kEmpty);
    assert(ClassifyNestedLandTextureContent("textures\\ogc\\land_v7_k0.dd", expected).relation == NestedContentRelation::kOther);
    assert(ClassifyNestedLandTextureContent("textures\\ogc\\land_v7_k0.dds.bak", expected).relation == NestedContentRelation::kOther);
    assert(ClassifyNestedLandTextureContent("prefix\\textures\\ogc\\land_v7_k0.dds", expected).relation == NestedContentRelation::kOther);
    assert(ClassifyNestedLandTextureContent("Textures\\ogc\\land_v7_k0.dds", expected).relation == NestedContentRelation::kOther);
    assert(ClassifyNestedLandTextureContent("textures\\ogc\\land_v7_k0.DDS", expected).relation == NestedContentRelation::kOther);
    assert(ClassifyNestedLandTextureContent("textures\\ogc\\land_v7_k1.dds", { expected[0], expected[1], expected[1] }).relation == NestedContentRelation::kInvalid);
    const std::string embedded = std::string("textures\\ogc\\land_v7_k0") + '\0' + ".dds";
    assert(ClassifyNestedLandTextureContent(embedded, expected).relation == NestedContentRelation::kInvalid);
    const std::string embeddedExpected = std::string(expected[0]) + '\0';
    assert(ClassifyNestedLandTextureContent(expected[0], { embeddedExpected, expected[1], expected[2] }).relation == NestedContentRelation::kInvalid);
    assert(ClassifyNestedLandTextureContent(expected[0], { expected[0], expected[0], expected[2] }).relation == NestedContentRelation::kInvalid);
    const char terminated[] = "textures\\ogc\\land_v7_k1.dds";
    assert(BoundedRuntimeContent(terminated, sizeof(terminated)).value() == expected[1]);
    assert(BoundedRuntimeContent(terminated, expected[1].size()).has_value() == false);
    const char firstNul[] = { '\0', 'x' };
    const auto firstNulView = BoundedRuntimeContent(firstNul, sizeof(firstNul));
    assert(firstNulView.has_value() && firstNulView->empty());
    assert(ClassifyNestedLandTextureContent(*firstNulView, expected).relation ==
        NestedContentRelation::kEmpty);
    const char oversized[] = "unterminated";
    assert(!BoundedRuntimeContent(oversized, sizeof(oversized) - 1u));
    assert(!BoundedRuntimeContent(nullptr, 32u));
    assert(NestedContentRelationName(NestedContentRelation::kK2) == "K2-content");
    return 0;
}
