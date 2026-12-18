#include "ogc/CollisionCapsule.h"

#include "../src/CollisionExactArithmetic.h"
#include "../src/CollisionCapsuleFilter.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cfenv>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <iostream>

namespace
{
    using namespace ogc;

    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    CollisionTriangle Triangle(float offset = 0.0F)
    {
        CollisionTriangle triangle{};
        triangle.key = { 1u, 1u };
        triangle.vertices = {
            CollisionVec3{ offset, 0.0F, 0.0F },
            CollisionVec3{ offset + 2.0F, 0.0F, 0.0F },
            CollisionVec3{ offset, 2.0F, 0.0F } };
        triangle.bounds.minimum = triangle.vertices[0];
        triangle.bounds.maximum = triangle.vertices[0];
        for (const auto& vertex : triangle.vertices) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                triangle.bounds.minimum[axis] = (std::min)(
                    triangle.bounds.minimum[axis], vertex[axis]);
                triangle.bounds.maximum[axis] = (std::max)(
                    triangle.bounds.maximum[axis], vertex[axis]);
            }
        }
        return triangle;
    }

    CollisionCapsule Capsule(
        CollisionVec3 start,
        CollisionVec3 end,
        float radius)
    {
        return { start, end, radius };
    }

    bool Overlap(const CollisionCapsule& capsule,
        const CollisionTriangle& triangle)
    {
        const auto result = QueryNormalizedCapsuleTriangleOverlap(capsule, triangle);
        const auto classification = ClassifyNormalizedCapsuleTriangleOverlap(capsule, triangle);
        Require(result.status == classification.status,
            "classification-only filter agrees with exact distance query");
        return result.status == CollisionCapsuleOverlapStatus::overlap;
    }

    void TestFeaturesAndBoundary()
    {
        const auto triangle = Triangle();
        Require(Overlap(Capsule({ 0.5F, 0.5F, -1.0F },
            { 0.5F, 0.5F, 1.0F }, 0.01F), triangle),
            "segment intersects triangle face");
        Require(Overlap(Capsule({ -1.0F, 0.0F, -1.0F },
            { 1.0F, 0.0F, 1.0F }, 0.01F), triangle),
            "segment intersects triangle edge");
        Require(Overlap(Capsule({ -1.0F, -1.0F, -1.0F },
            { 1.0F, 1.0F, 1.0F }, 0.01F), triangle),
            "segment intersects triangle vertex");
        Require(!Overlap(Capsule({ 0.5F, 0.5F, 2.0F },
            { 0.5F, 0.5F, 3.0F }, 0.5F), triangle),
            "parallel separated segment does not overlap");
        Require(Overlap(Capsule({ 0.5F, 0.5F, 0.0F },
            { 0.5F, 0.5F, 1.0F }, 0.01F), triangle),
            "segment endpoint on triangle overlaps");
        Require(Overlap(Capsule({ 0.5F, 0.5F, 1.0F },
            { 0.5F, 0.5F, 2.0F }, 1.0F), triangle),
            "inclusive tangency boundary overlaps");
        Require(!Overlap(Capsule({ 0.5F, 0.5F, 1.0F },
            { 0.5F, 0.5F, 2.0F }, 0.999F), triangle),
            "just separated capsule does not overlap");
        Require(Overlap(Capsule({ 0.5F, 0.5F, 1.0F },
            { 0.5F, 0.5F, -1.0F }, 0.01F), triangle),
            "reversed segment has the same overlap result");
    }

    void TestPermutationAndContainment()
    {
        const auto original = Triangle();
        const std::array<std::array<std::size_t, 3>, 6> permutations{{
            { 0u, 1u, 2u }, { 0u, 2u, 1u }, { 1u, 0u, 2u },
            { 1u, 2u, 0u }, { 2u, 0u, 1u }, { 2u, 1u, 0u } }};
        const auto capsule = Capsule({ 0.25F, 0.25F, -1.0F },
            { 0.25F, 0.25F, 1.0F }, 0.1F);
        for (const auto& permutation : permutations) {
            auto triangle = original;
            triangle.vertices = { original.vertices[permutation[0]],
                original.vertices[permutation[1]],
                original.vertices[permutation[2]] };
            Require(Overlap(capsule, triangle),
                "triangle winding/permutation preserves overlap");
        }
        Require(Overlap(Capsule({ 0.5F, 0.5F, 0.0F },
            { 0.5F, 0.5F, 0.5F }, 0.1F), original),
            "capsule segment contained by triangle overlaps");
    }

    void TestNearParallelCoplanarAndFeatureTangencies()
    {
        const auto triangle = Triangle();
        Require(Overlap(Capsule({ -1.0F, 0.5F, 0.001F },
            { 3.0F, 0.500001F, 0.0011F }, 0.01F), triangle),
            "near-parallel segment with a small plane separation overlaps");
        Require(!Overlap(Capsule({ -1.0F, 0.5F, 1.0F },
            { 3.0F, 0.500001F, 1.0001F }, 0.5F), triangle),
            "near-parallel separated segment does not overlap");
        Require(Overlap(Capsule({ 0.25F, 0.25F, 0.0F },
            { 1.5F, 0.25F, 0.0F }, 0.001F), triangle),
            "coplanar segment through the triangle overlaps");
        Require(!Overlap(Capsule({ 3.0F, 0.25F, 0.0F },
            { 4.0F, 0.25F, 0.0F }, 0.1F), triangle),
            "coplanar separated segment does not overlap");

        // These use exact unit distances to identify the closest edge and
        // vertex. The inclusive result is a project policy, not a Havok
        // tolerance claim.
        Require(Overlap(Capsule({ 0.25F, 1.0F, 0.0F },
            { 1.25F, 1.0F, 0.0F }, 1.0F), triangle),
            "edge tangency is inclusive");
        Require(Overlap(Capsule({ 0.0F, 0.0F, 1.0F },
            { 0.0F, 0.0F, 2.0F }, 1.0F), triangle),
            "vertex tangency is inclusive");
    }

    void TestLargeFiniteFeatureTangency()
    {
        const auto triangle = Triangle(1.0e6F);
        Require(Overlap(Capsule({ 1.0e6F, 0.0F, 1.0F },
            { 1.0e6F, 0.0F, 2.0F }, 1.0F), triangle),
            "large finite binary32 vertex tangency is inclusive");
    }

    void TestNearlyParallelThinTriangleCrossing()
    {
        auto triangle = Triangle();
        triangle.vertices = { CollisionVec3{ 0.0F, 0.0F, 0.0F },
            CollisionVec3{ 32768.0F, 1.0F, 0.0F },
            CollisionVec3{ 65536.0F, 2.0F + 0x1p-20F, 0.0F } };
        triangle.bounds = { { 0.0F, 0.0F, 0.0F },
            { 65536.0F, 2.0F + 0x1p-20F, 0.0F } };
        const auto capsule = Capsule({ -32768.0F, -1.0F - 0x1p-10F, 0.0F },
            { 98304.0F, 3.0F + 0x1p-11F, 0.0F }, 0x1p-20F);
        // Exact rational feature enumeration establishes an interior
        // coplanar crossing. Subtracting squared dot products used to lose
        // the small nonparallel denominator and report distance ~2^-12.
        const auto result = QueryNormalizedCapsuleTriangleOverlap(capsule, triangle);
        Require(result.status == CollisionCapsuleOverlapStatus::overlap &&
                result.minimumDistanceSquared == 0.0,
            "nearly parallel coplanar edges must retain their exact crossing");
    }

    void TestNonIntegralTangencyAndAdjacentRadii()
    {
        auto triangle = Triangle();
        constexpr float length = 234.382537841796875F;
        constexpr float radius = 33.0634765625F;
        triangle.vertices = { CollisionVec3{}, CollisionVec3{ length, 0.0F, 0.0F },
            CollisionVec3{ 0.0F, length, 0.0F } };
        triangle.bounds = { {}, { length, length, 0.0F } };
        auto capsule = Capsule({ 46.876506805419921875F, 46.876506805419921875F, radius },
            { 70.31475830078125F, 70.31475830078125F, radius }, radius);
        Require(Overlap(capsule, triangle),
            "nonintegral exact face tangency must not round into a miss");
        capsule.radius = std::nextafter(radius, 0.0F);
        Require(!Overlap(capsule, triangle), "one binary32 radius ULP below tangency is separated");
        capsule.radius = std::nextafter(radius, std::numeric_limits<float>::infinity());
        Require(Overlap(capsule, triangle), "one binary32 radius ULP above tangency overlaps");
    }

    void TestExactIntegerCarryBorrowAndOverflow()
    {
        using Arithmetic = ogc::detail::CollisionExactArithmetic;
        using Integer = ogc::detail::CollisionExactInteger;
        Arithmetic arithmetic;
        const auto one = Arithmetic::One();
        const auto power32 = arithmetic.FromBinary32(0x1p32F, 0);
        const auto allOnes = arithmetic.Subtract(power32, one);
        const auto square = arithmetic.Multiply(allOnes, allOnes);
        const auto expectedSquare = arithmetic.Add(arithmetic.Subtract(
            arithmetic.FromBinary32(0x1p64F, 0),
            arithmetic.FromBinary32(0x1p33F, 0)), one);
        Require(Integer::Compare(square, expectedSquare) == 0 && arithmetic.Valid(),
            "full-limb multiplication retains both product and carry");
        Require(Integer::Compare(arithmetic.Add(Arithmetic::Negate(square), one),
                    Arithmetic::Negate(arithmetic.Subtract(square, one))) == 0,
            "signed addition preserves a cross-limb borrow");

        const auto tiny = arithmetic.FromBinary32(std::numeric_limits<float>::denorm_min(), -149);
        const auto huge = arithmetic.FromBinary32(std::numeric_limits<float>::max(), -149);
        Require(Integer::Compare(tiny, one) == 0 &&
                    Integer::Compare(arithmetic.Subtract(arithmetic.Add(huge, tiny), huge), one) == 0,
            "full binary32 exponent span retains a subnormal addend");

        // Construct 2^3071 without overflowing, then exercise the largest
        // 3072-bit magnitude and its exact multiplication by one.
        auto top = arithmetic.FromBinary32(0x1p23F, 0);
        const auto factor = arithmetic.FromBinary32(0x1p127F, 0);
        for (std::size_t index = 0u; index < 24u; ++index) {
            top = arithmetic.Multiply(top, factor);
        }
        const auto maximum = arithmetic.Add(top, arithmetic.Subtract(top, one));
        Require(arithmetic.Valid() && Integer::Compare(
                    arithmetic.Multiply(maximum, one), maximum) == 0,
            "maximum retained integer supports an exact unit product");
        const auto overflow = arithmetic.Add(maximum, one);
        (void)overflow;
        Require(!arithmetic.Valid(), "integer capacity overflow is explicit");
        const auto later = arithmetic.Add(one, one);
        (void)later;
        Require(!arithmetic.Valid(), "later arithmetic cannot erase an overflow");
    }

    void TestIntervalFilterAndRoundingModes()
    {
        const auto triangle = Triangle();
        const auto hit = Capsule({ 0.5F, 0.5F, -1.0F }, { 0.5F, 0.5F, 2.0F }, 0.125F);
        const auto miss = Capsule({ 3.0F, 3.0F, -1.0F }, { 3.0F, 3.0F, 2.0F }, 0.125F);
        const auto tangent = Capsule({ 0.5F, 0.5F, 1.0F }, { 0.5F, 0.5F, 2.0F }, 1.0F);
        const auto originalMode = std::fegetround();
        for (const int mode : { FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO }) {
            Require(std::fesetround(mode) == 0, "test floating-point rounding mode is available");
            const auto filteredHit = detail::CollisionCapsuleFilter(hit, triangle).Evaluate();
            const auto filteredMiss = detail::CollisionCapsuleFilter(miss, triangle).Evaluate();
            Require(filteredHit == CollisionCapsuleOverlapStatus::overlap &&
                        filteredMiss == CollisionCapsuleOverlapStatus::noOverlap,
                "outward enclosures certify clear hit and miss under each rounding mode");
            Require(!detail::CollisionCapsuleFilter(tangent, triangle).Evaluate().has_value(),
                "tangent enclosure uncertainty falls back to exact arithmetic");
            Require(Overlap(hit, triangle) && !Overlap(miss, triangle) && Overlap(tangent, triangle),
                "filtered and exact classes agree under each rounding mode");
        }
        Require(std::fesetround(originalMode) == 0, "restore caller rounding mode");

        detail::CollisionIntervalArithmetic arithmetic;
        const auto tiny = arithmetic.FromBinary32(std::numeric_limits<float>::denorm_min());
        Require(tiny.lower == 0x1p-149 && tiny.upper == 0x1p-149 && arithmetic.Valid(),
            "binary32 subnormal conversion retains its exact binary64 value");
        const auto minimumNormal = detail::CollisionInterval{ 0x1p-1022, 0x1p-1022 };
        const auto half = detail::CollisionInterval{ 0.5, 0.5 };
        const auto underflow = arithmetic.Multiply(minimumNormal, half);
        (void)underflow;
        Require(!arithmetic.Valid(), "subnormal enclosure is refused instead of certifying a class");
        const auto subsequent = arithmetic.FromBinary32(1.0F);
        (void)subsequent;
        Require(!arithmetic.Valid(), "later conversions cannot erase enclosure invalidation");
    }

    void TestValidationAndLargeFinite()
    {
        auto triangle = Triangle(1.0e6F);
        const auto large = QueryNormalizedCapsuleTriangleOverlap(
            Capsule({ 1.0e6F + 0.5F, 0.5F, -1.0e4F },
                { 1.0e6F + 0.5F, 0.5F, 1.0e4F }, 1.0F), triangle);
        Require(large.status == CollisionCapsuleOverlapStatus::overlap,
            "large finite coordinates remain deterministic");

        auto invalid = Capsule({ 0.0F, 0.0F, 0.0F },
            { 0.0F, 0.0F, 1.0F }, 0.0F);
        Require(QueryNormalizedCapsuleTriangleOverlap(invalid, triangle).status ==
                CollisionCapsuleOverlapStatus::invalidInput,
            "zero radius is rejected");
        invalid.radius = std::numeric_limits<float>::quiet_NaN();
        Require(QueryNormalizedCapsuleTriangleOverlap(invalid, triangle).status ==
                CollisionCapsuleOverlapStatus::invalidInput,
            "nonfinite radius is rejected");
        invalid = Capsule({ 0.0F, 0.0F, 0.0F },
            { 0.0F, 0.0F, 0.0F }, 1.0F);
        Require(QueryNormalizedCapsuleTriangleOverlap(invalid, triangle).status ==
                CollisionCapsuleOverlapStatus::invalidInput,
            "zero-length segment is rejected");
        invalid = Capsule({ 0.0F, 0.0F, std::numeric_limits<float>::infinity() },
            { 0.0F, 0.0F, 1.0F }, 1.0F);
        Require(QueryNormalizedCapsuleTriangleOverlap(invalid, triangle).status ==
                CollisionCapsuleOverlapStatus::invalidInput,
            "nonfinite segment coordinate is rejected");
        auto degenerate = triangle;
        degenerate.vertices[2] = degenerate.vertices[1];
        Require(QueryNormalizedCapsuleTriangleOverlap(
                    Capsule({ 0.0F, 0.0F, -1.0F },
                        { 0.0F, 0.0F, 1.0F }, 1.0F), degenerate).status ==
                CollisionCapsuleOverlapStatus::invalidInput,
            "degenerate triangle is rejected");
    }
    void TestExactSharedValidationAcrossVertexOrders()
    {
        auto triangle = Triangle();
        triangle.vertices = { CollisionVec3{ 0x1p100F, 0x1p100F, 0.0F },
            CollisionVec3{}, CollisionVec3{ 1.0F, 0.0F, 0.0F } };
        triangle.bounds = { {}, { 0x1p100F, 0x1p100F, 0.0F } };
        const auto capsule = Capsule({ 0.5F, 0.25F, -1.0F }, { 0.5F, 0.25F, 1.0F }, 0.125F);
        // The former shared validator lost the unit offset when the large
        // vertex came first. Exact area admission now preserves every order.
        const auto original = triangle.vertices;
        std::array<std::size_t, 3> order{ 0u, 1u, 2u };
        do {
            triangle.vertices = { original[order[0]], original[order[1]], original[order[2]] };
            Require(static_cast<bool>(ValidateCollisionTriangle(triangle)) && Overlap(capsule, triangle),
                "exact shared validation retains nonzero area under every vertex order");
        } while (std::next_permutation(order.begin(), order.end()));
    }
}

int main()
{
    TestFeaturesAndBoundary();
    TestPermutationAndContainment();
    TestNearParallelCoplanarAndFeatureTangencies();
    TestLargeFiniteFeatureTangency();
    TestNearlyParallelThinTriangleCrossing();
    TestNonIntegralTangencyAndAdjacentRadii();
    TestExactIntegerCarryBorrowAndOverflow();
    TestIntervalFilterAndRoundingModes();
    TestValidationAndLargeFinite();
    TestExactSharedValidationAcrossVertexOrders();
    std::cout << "normalized capsule overlap tests passed\n";
    return EXIT_SUCCESS;
}
