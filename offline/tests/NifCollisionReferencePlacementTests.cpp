#include "ogc/NifCollisionReferencePlacement.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    ogc::CollisionTriangle Triangle()
    {
        ogc::CollisionTriangle result;
        result.key = { 7u, 11u };
        result.vertices = {
            ogc::CollisionVec3{ 0.0F, 0.0F, 0.0F },
            ogc::CollisionVec3{ 1.0F, 0.0F, 0.0F },
            ogc::CollisionVec3{ 0.0F, 1.0F, 0.0F } };
        result.bounds.minimum = { 0.0F, 0.0F, 0.0F };
        result.bounds.maximum = { 1.0F, 1.0F, 0.0F };
        return result;
    }

    ogc::NifCollisionOwnerAttachmentResult Owner()
    {
        ogc::NifCollisionOwnerAttachmentResult result;
        result.status =
            ogc::NifCollisionOwnerAttachmentStatus::normalizedOwnerSpaceReady;
        result.semanticBlockers =
            ogc::NifCollisionSemanticBlocker::targetBodyAssociationUnknown;
        result.serializedCollisionLayer = 7u;
        result.triangles.push_back(Triangle());
        return result;
    }

    ogc::PhysicalReferenceRow Reference(
        std::array<float, 3> position = {},
        std::array<float, 3> rotation = {},
        float scale = 1.0F)
    {
        ogc::PhysicalReferenceRow result;
        result.reference = { 4u };
        result.base = { 5u };
        result.position = position;
        result.rotationRadians = rotation;
        result.scale = scale;
        return result;
    }

    void TestSummaryDiagnosticVocabulary()
    {
        using Error = ogc::NifCollisionReferencePlacementSummaryError;
        Require(
            ogc::NifCollisionReferencePlacementSummaryErrorMessage(Error::none)
                .empty(),
            "ready summary diagnostic is empty");
        const auto last = static_cast<std::uint8_t>(Error::collisionZeroArea);
        for (std::uint8_t value = 1u; value <= last; ++value) {
            const auto message =
                ogc::NifCollisionReferencePlacementSummaryErrorMessage(
                    static_cast<Error>(value));
            Require(!message.empty(), "summary diagnostic has public text");
            for (std::uint8_t prior = 1u; prior < value; ++prior) {
                Require(
                    message !=
                        ogc::NifCollisionReferencePlacementSummaryErrorMessage(
                            static_cast<Error>(prior)),
                    "summary diagnostic texts are unique");
            }
        }
    }

    void TestBoundedNativeRotationBits()
    {
        const auto positiveZero = ogc::EvaluateNativeRefrSinCos(0x00000000u);
        const auto negativeZero = ogc::EvaluateNativeRefrSinCos(0x80000000u);
        Require(
            positiveZero && positiveZero.sinBits == 0x00000000u &&
                positiveZero.cosBits == 0x3F800000u && negativeZero &&
                negativeZero.sinBits == 0x80000000u &&
                negativeZero.cosBits == 0x3F800000u,
            "bounded native trig preserves signed zero");

        const auto below = ogc::EvaluateNativeRefrSinCos(0x38FFFFFFu);
        const auto threshold = ogc::EvaluateNativeRefrSinCos(0x39000000u);
        const auto normal = ogc::EvaluateNativeRefrSinCos(0x3E800000u);
        const auto negative = ogc::EvaluateNativeRefrSinCos(0xBE800000u);
        Require(
            below && below.sinBits == 0x38FFFFFFu &&
                below.cosBits == 0x3F800000u && threshold &&
                threshold.sinBits == 0x39000000u &&
                threshold.cosBits == 0x3F800000u && normal &&
                normal.sinBits == 0x3E7D5777u &&
                normal.cosBits == 0x3F780AA5u && negative &&
                negative.sinBits == 0xBE7D5777u &&
                negative.cosBits == 0x3F780AA5u,
            "tiny threshold and normal reduction are bit exact");

        const std::array<std::uint32_t, 9> fixtureExpected{
            0x343BBBE0u, 0xBF7FFE38u, 0x3BF1EFB1u,
            0x3F7F6260u, 0x3A06341Cu, 0x3D8DF3D9u,
            0xBD8DF4D6u, 0x3BF15AA0u, 0x3F7F6099u };
        const auto fixture = ogc::BuildNativeRefrRotation(
            { 0x3D8E1200u, 0xBBF1F041u, 0x4096CBE4u });
        Require(
            fixture && fixture.matrixBits == fixtureExpected,
            "captured noncommuting fixture matrix is bit exact");

        const std::array<std::uint32_t, 9> associationExpected{
            0x3EC7AFF3u, 0x3D4F92D8u, 0x3F6B5EAAu,
            0x3F5FD781u, 0x3E95D846u, 0xBEC62A92u,
            0xBE93CFD3u, 0x3F74726Cu, 0x3D8F0465u };
        const auto association = ogc::BuildNativeRefrRotation(
            { 0xC0911593u, 0x4089DC99u, 0x405154E0u });
        Require(
            association && association.matrixBits == associationExpected,
            "right-associated binary32 matrix sequencing is exact");

        const auto finiteUnsupported = ogc::EvaluateNativeRefrSinCos(
            std::bit_cast<std::uint32_t>(9999.0F));
        const auto nonFinite = ogc::EvaluateNativeRefrSinCos(0x7F800000u);
        Require(
            finiteUnsupported.status ==
                    ogc::NativeRefrRotationStatus::
                        argumentOutOfSupportedDomain &&
                nonFinite.status ==
                    ogc::NativeRefrRotationStatus::nonFiniteInput,
            "unimplemented native helper domains fail closed");
    }

    void TestIdentityTranslationAndBits()
    {
        const auto result = ogc::PlaceNifCollisionReference(
            Reference({ 2.0F, 3.0F, 4.0F }), Owner());
        Require(static_cast<bool>(result), "identity placement is ready");
        Require(result.triangles.size() == 1u, "one triangle is retained");
        Require(
            result.triangles.front().vertices[1] ==
                ogc::CollisionVec3{ 3.0F, 3.0F, 4.0F },
            "translation is applied in reference space");
        Require(
            result.triangles.front().bounds.minimum ==
                    ogc::CollisionVec3{ 2.0F, 3.0F, 4.0F } &&
                result.triangles.front().bounds.maximum ==
                    ogc::CollisionVec3{ 3.0F, 4.0F, 4.0F },
            "triangle bounds are exact");
        Require(
            result.stableReferenceBodyIdentity == 5u &&
                result.triangles.front().key.body == 5u &&
                result.triangles.front().key.triangle == 11u &&
                result.serializedCollisionLayer == 7u,
            "placement assigns snapshot-local reference body metadata");
        Require(
            result.ownerSemanticBlockers ==
                ogc::NifCollisionSemanticBlocker::targetBodyAssociationUnknown,
            "owner semantic blockers are preserved");
        Require(
            result.rawPlacementBits[0] == 0x40000000u &&
                result.rawPlacementBits[6] == 0x3F800000u,
            "raw placement bits are retained");
        const std::array<std::uint32_t, 9> identity{
            0x3F800000u, 0u, 0u,
            0u, 0x3F800000u, 0u,
            0u, 0u, 0x3F800000u };
        Require(
            result.nativeRotationBits &&
                *result.nativeRotationBits == identity,
            "exact native REFR rotation bits are retained");
        Require(
            result.geometryDigest ==
                "b3cdc5cb204302da97481ae5604554274e3ad3df10948793945161dc1135520b",
            "canonical identity digest is fixed");
        Require(
            result.geometryDigest ==
                ogc::PlaceNifCollisionReference(
                    Reference({ 2.0F, 3.0F, 4.0F }), Owner())
                    .geometryDigest,
            "canonical identity digest is stable across runs");
    }

    std::array<double, 3> ReverseOrderVertex(
        const std::array<float, 3>& radians,
        const std::array<double, 3>& source)
    {
        const double sx = std::sin(static_cast<double>(radians[0]));
        const double cx = std::cos(static_cast<double>(radians[0]));
        const double sy = std::sin(static_cast<double>(radians[1]));
        const double cy = std::cos(static_cast<double>(radians[1]));
        const double sz = std::sin(static_cast<double>(radians[2]));
        const double cz = std::cos(static_cast<double>(radians[2]));
        const std::array<double, 9> rx{
            1.0, 0.0, 0.0,
            0.0, cx, -sx,
            0.0, sx, cx };
        const std::array<double, 9> ry{
            cy, 0.0, sy,
            0.0, 1.0, 0.0,
            -sy, 0.0, cy };
        const std::array<double, 9> rz{
            cz, -sz, 0.0,
            sz, cz, 0.0,
            0.0, 0.0, 1.0 };
        std::array<double, 9> reversed{};
        // Form Rx*Ry*Rz explicitly to keep the comparison unambiguous.
        for (std::size_t row = 0u; row < 3u; ++row) {
            for (std::size_t column = 0u; column < 3u; ++column) {
                for (std::size_t k = 0u; k < 3u; ++k) {
                    for (std::size_t j = 0u; j < 3u; ++j)
                        reversed[row * 3u + column] +=
                            rx[row * 3u + k] * ry[k * 3u + j] *
                            rz[j * 3u + column];
                }
            }
        }
        std::array<double, 3> result{};
        for (std::size_t row = 0u; row < 3u; ++row)
            for (std::size_t k = 0u; k < 3u; ++k)
                result[row] += reversed[row * 3u + k] * source[k];
        return result;
    }

    void TestEulerOrderAndNegativeScale()
    {
        constexpr float halfPi = 1.57079632679489661923F;
        const auto z = ogc::PlaceNifCollisionReference(
            Reference({}, {}, -2.0F), Owner());
        Require(
            z && z.triangles.front().vertices[1] ==
                ogc::CollisionVec3{ -2.0F, 0.0F, 0.0F },
            "negative scale is accepted");

        const auto x = ogc::PlaceNifCollisionReference(
            Reference({}, { halfPi, 0.0F, 0.0F }), Owner());
        Require(
            x && std::abs(x.triangles.front().vertices[2][2] - 1.0F) < 1e-6F,
            "active X rotation is applied");

        const auto y = ogc::PlaceNifCollisionReference(
            Reference({}, { 0.0F, halfPi, 0.0F }), Owner());
        Require(
            y && std::abs(y.triangles.front().vertices[1][2] + 1.0F) < 1e-6F,
            "active Y rotation is applied");

        const auto zRotation = ogc::PlaceNifCollisionReference(
            Reference({}, { 0.0F, 0.0F, halfPi }), Owner());
        Require(
            zRotation &&
                std::abs(zRotation.triangles.front().vertices[1][1] - 1.0F) <
                    1e-6F,
            "active Z rotation is applied");

        const auto composed = ogc::PlaceNifCollisionReference(
            Reference({}, { halfPi, halfPi, halfPi }), Owner());
        Require(
            static_cast<bool>(composed),
            "noncommuting Euler composition is ready");
        Require(
            composed.triangles.front().key.body ==
                    ogc::StableNifCollisionReferenceBodyIdentity(
                        Reference().reference) &&
                composed.triangles.front().key.triangle ==
                    Owner().triangles.front().key.triangle,
            "reference body identity replaces the owner body while the triangle ordinal is preserved");
        const auto& first = composed.triangles.front().vertices[1];
        const auto& second = composed.triangles.front().vertices[2];
        Require(
            std::abs(first[0]) < 1e-6F && std::abs(first[1]) < 1e-6F &&
                std::abs(first[2] + 1.0F) < 1e-6F &&
                std::abs(second[0]) < 1e-6F &&
                std::abs(second[1] - 1.0F) < 1e-6F &&
                std::abs(second[2]) < 1e-6F,
            "transposed native REFR matrix preserves the active diagnostic convention");
        const auto reversed = ReverseOrderVertex(
            { halfPi, halfPi, halfPi }, { 1.0, 0.0, 0.0 });
        Require(
            std::abs(static_cast<double>(first[0]) - reversed[0]) > 0.1 ||
                std::abs(static_cast<double>(first[1]) - reversed[1]) > 0.1 ||
                std::abs(static_cast<double>(first[2]) - reversed[2]) > 0.1,
            "reversed Euler multiplication order differs");
        Require(
            composed.bounds.has_value() &&
                std::abs(composed.bounds->minimum[0]) < 1e-6F &&
                std::abs(composed.bounds->minimum[1]) < 1e-6F &&
                std::abs(composed.bounds->minimum[2] + 1.0F) < 1e-6F &&
                std::abs(composed.bounds->maximum[0]) < 1e-6F &&
                std::abs(composed.bounds->maximum[1] - 1.0F) < 1e-6F &&
                std::abs(composed.bounds->maximum[2]) < 1e-6F,
            "noncommuting placement AABB is exact within float tolerance");
    }

    void TestFailuresAndLimits()
    {
        const auto zero = ogc::PlaceNifCollisionReference(
            Reference({}, {}, 0.0F), Owner());
        Require(
            zero.status ==
                ogc::NifCollisionReferencePlacementStatus::zeroScale,
            "zero scale is rejected");

        const auto unsupported = ogc::PlaceNifCollisionReference(
            Reference(
                {},
                { 9999.0F, 0.0F, 0.0F }),
            Owner());
        Require(
            unsupported.status ==
                    ogc::NifCollisionReferencePlacementStatus::
                        unsupportedRotationDomain &&
                !unsupported.nativeRotationBits &&
                unsupported.triangles.empty(),
            "placement rejects angles outside the promoted native domain");

        auto nonfinite = Reference();
        nonfinite.position[0] = std::numeric_limits<float>::quiet_NaN();
        const auto nan = ogc::PlaceNifCollisionReference(nonfinite, Owner());
        Require(
            nan.status ==
                ogc::NifCollisionReferencePlacementStatus::nonFiniteInput,
            "non-finite DATA is rejected");

        auto overflowOwner = Owner();
        overflowOwner.triangles.front().vertices[1][0] =
            1.0e20F;
        overflowOwner.triangles.front().bounds.maximum[0] = 1.0e20F;
        auto overflow = Reference({}, {}, 4.0e18F);
        const auto range = ogc::PlaceNifCollisionReference(
            overflow, overflowOwner);
        Require(
            range.status ==
                ogc::NifCollisionReferencePlacementStatus::floatRangeOverflow,
            "binary32 range overflow is rejected");

        const auto degenerate = ogc::PlaceNifCollisionReference(
            Reference({ 1.0e20F, 1.0e20F, 1.0e20F }), Owner());
        Require(
            degenerate.status ==
                    ogc::NifCollisionReferencePlacementStatus::
                        degenerateAfterFloatConversion &&
                degenerate.failingTriangle == 0u &&
                degenerate.triangles.empty(),
            "post-conversion binary32 degeneracy is rejected transactionally");

        ogc::NifCollisionReferencePlacementLimits limits;
        limits.maximumTriangles = 1u;
        limits.maximumWork = 0u;
        const auto limited = ogc::PlaceNifCollisionReference(
            Reference(), Owner(), limits);
        Require(
            limited.status ==
                ogc::NifCollisionReferencePlacementStatus::resourceLimit &&
                limited.triangles.empty() && limited.geometryDigest.empty() &&
                limited.retainedBytes == limited.stringBytes,
            "resource failures release retained geometry transactionally");
        auto narrowed = ogc::NifCollisionReferencePlacementLimits{};
        narrowed.maximumTriangles = 1u;
        narrowed.maximumWork = 1u;
        narrowed.maximumRetainedBytes = sizeof(ogc::CollisionTriangle);
        const auto narrowedResult = ogc::PlaceNifCollisionReference(
            Reference(), Owner(), narrowed);
        Require(
            narrowedResult.status ==
                    ogc::NifCollisionReferencePlacementStatus::resourceLimit &&
                narrowedResult.triangles.empty() &&
                narrowedResult.geometryDigest.empty() &&
                narrowedResult.retainedBytes == narrowedResult.stringBytes,
            "narrowed retained capacity releases all placement geometry");
        auto tiny = ogc::NifCollisionReferencePlacementLimits{};
        tiny.maximumRetainedBytes = 1u;
        const auto tinyPreflight = ogc::PlaceNifCollisionReference(
            Reference(), Owner(), tiny);
        Require(
            tinyPreflight.status ==
                    ogc::NifCollisionReferencePlacementStatus::resourceLimit &&
                tinyPreflight.error.empty() &&
                tinyPreflight.retainedBytes <= tiny.maximumRetainedBytes,
            "tiny preflight cap drops an error that cannot fit");
        const auto tinyZeroScale = ogc::PlaceNifCollisionReference(
            Reference({}, {}, 0.0F), Owner(), tiny);
        Require(
            tinyZeroScale.status ==
                    ogc::NifCollisionReferencePlacementStatus::zeroScale &&
                tinyZeroScale.error.empty() &&
                tinyZeroScale.retainedBytes <= tiny.maximumRetainedBytes,
            "tiny semantic failure retains no over-limit error capacity");

        const auto unavailable = ogc::PlaceNifCollisionReference(
            Reference(), ogc::NifCollisionOwnerAttachmentResult{});
        Require(
            unavailable.status ==
                ogc::NifCollisionReferencePlacementStatus::ownerUnavailable,
            "unavailable owner geometry remains non-ready");
    }
}

int main()
{
    TestSummaryDiagnosticVocabulary();
    TestBoundedNativeRotationBits();
    TestIdentityTranslationAndBits();
    TestEulerOrderAndNegativeScale();
    TestFailuresAndLimits();
    std::cout << "NifCollisionReferencePlacementTests: all tests passed\n";
}
