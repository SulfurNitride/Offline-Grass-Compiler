#include "ogc/NormalizedCollisionSceneProvider.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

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

    FormKey Key(std::string plugin, std::uint32_t localId)
    {
        return { std::move(plugin), localId };
    }

    GrassSceneCellIdentity Identity(std::int32_t coordinate)
    {
        return {
            Key("World.esm", 1u),
            Key("Cell.esp", 2u),
            { coordinate, -coordinate } };
    }

    CollisionTriangle Triangle(
        std::uint64_t body,
        std::uint64_t triangle,
        float z,
        float x = 0.0F)
    {
        CollisionTriangle result{};
        result.key = { body, triangle };
        result.vertices = {
            CollisionVec3{ x, 0.0F, z },
            CollisionVec3{ x + 1.0F, 0.0F, z },
            CollisionVec3{ x, 1.0F, z } };
        result.bounds.minimum = result.vertices[0];
        result.bounds.maximum = result.vertices[0];
        for (const auto& vertex : result.vertices) {
            for (std::size_t axis = 0u; axis < 3u; ++axis) {
                result.bounds.minimum[axis] = (std::min)(
                    result.bounds.minimum[axis], vertex[axis]);
                result.bounds.maximum[axis] = (std::max)(
                    result.bounds.maximum[axis], vertex[axis]);
            }
        }
        return result;
    }

    NgioBodyMetadata Body(
        std::uint64_t bodyId,
        std::uint8_t layer,
        std::optional<FormKey> base = std::nullopt)
    {
        return { bodyId, layer, std::nullopt, std::move(base) };
    }

    NgioCastRequest RayRequest(float start = -1.0F, float end = 3.0F)
    {
        NgioCastRequest request{};
        request.shape = NgioCastShape::ray;
        request.start = { 0.25F, 0.25F, start };
        request.end = { 0.25F, 0.25F, end };
        request.verticalSpan = end - start;
        return request;
    }

    NgioCastRequest CapsuleRequest(float start = -1.0F, float end = 1.0F,
        float radius = 0.1F)
    {
        NgioCastRequest request{};
        request.shape = NgioCastShape::capsule;
        request.start = { 0.25F, 0.25F, start };
        request.end = { 0.25F, 0.25F, end };
        request.capsuleRadius = radius;
        request.verticalSpan = std::abs(end - start);
        request.halfExtents = { radius, radius, request.verticalSpan * 0.5F };
        return request;
    }

    NormalizedCollisionSceneDefinition Definition(
        const GrassSceneCellIdentity& identity,
        std::span<const CollisionTriangle> triangles,
        std::span<const NgioBodyMetadata> bodies)
    {
        return { identity, triangles, bodies };
    }

    void RequireIdentity(
        const GrassSceneCellIdentity& left,
        const GrassSceneCellIdentity& right,
        const char* message)
    {
        Require(left == right, message);
    }

    void TestBuildStatesAndExplicitEmpty()
    {
        NormalizedCollisionSceneProvider provider;
        const auto identity = Identity(1);
        const auto before = provider.CheckScene(identity);
        Require(!provider.Ready(), "new provider is not ready");
        Require(before.status == NgioProviderStatus::unsupported &&
                    before.reportedIdentity == nullptr,
                "unbuilt provider distinguishes unavailable scene");

        std::array triangles{ Triangle(1u, 1u, 0.0F) };
        std::array<NgioBodyMetadata, 0> noBodies{};
        std::array definitions{
            Definition(identity, triangles, noBodies) };
        const auto failed = provider.Build(definitions);
        Require(
            failed.status ==
                NormalizedCollisionProviderStatus::missingBodyMetadata,
            "missing body metadata fails build");
        Require(!provider.Ready() && provider.SceneCount() == 0u,
            "failed build rolls provider back to not-ready");
        const auto afterFailure = provider.QueryRay(identity, RayRequest());
        Require(afterFailure.status == NgioProviderStatus::unsupported &&
                    afterFailure.reportedIdentity == nullptr,
                "post-failure query is explicit unsupported");

        std::array<CollisionTriangle, 0> noTriangles{};
        std::array<NgioBodyMetadata, 0> emptyBodies{};
        definitions[0] = Definition(identity, noTriangles, emptyBodies);
        const auto built = provider.Build(definitions);
        Require(static_cast<bool>(built) && provider.Ready(),
            "explicit empty scene builds successfully");
        const auto availability = provider.CheckScene(identity);
        Require(availability.status == NgioProviderStatus::ready &&
                    availability.reportedIdentity != nullptr &&
                    *availability.reportedIdentity == identity,
                "explicit empty scene is known and ready");
        const auto emptyQuery = provider.QueryRay(identity, RayRequest());
        Require(emptyQuery.status == NgioProviderStatus::noHit &&
                    emptyQuery.reportedIdentity != nullptr &&
                    *emptyQuery.reportedIdentity == identity &&
                    emptyQuery.hits.empty() &&
                    emptyQuery.bodies.empty(),
                "known empty scene returns no-hit rather than unsupported");
        const auto unknown = provider.QueryRay(Identity(8), RayRequest());
        Require(unknown.status == NgioProviderStatus::unsupported &&
                    unknown.reportedIdentity == nullptr,
            "unknown identity is not treated as empty scene");

        const std::array<NormalizedCollisionSceneDefinition, 0> none{};
        const auto emptyProviderBuild = provider.Build(none);
        Require(static_cast<bool>(emptyProviderBuild) && provider.Ready() &&
                    provider.SceneCount() == 0u,
            "empty definition set is a successful known-scene set");
        Require(provider.CheckScene(identity).status ==
                    NgioProviderStatus::unsupported,
            "successful empty set still has no implicit scene identity");
        // The previous result pointer is deliberately not dereferenced after
        // this rebuild; the new provider operation invalidates borrowed data.
        const auto rebuilt = provider.Build(definitions);
        Require(static_cast<bool>(rebuilt) && provider.Ready(),
            "rebuild establishes a fresh owned result state");
        const auto rebuiltAvailability = provider.CheckScene(identity);
        Require(rebuiltAvailability.reportedIdentity != nullptr &&
                    *rebuiltAvailability.reportedIdentity == identity,
            "rebuild returns a fresh provider-owned identity pointer");
    }

    void TestOwnershipAndDeterminism()
    {
        const auto identity = Identity(2);
        std::vector<CollisionTriangle> triangles{
            Triangle(2u, 4u, 0.0F), Triangle(1u, 7u, 0.0F) };
        std::vector<NgioBodyMetadata> bodies{
            Body(2u, 4u, Key("Base.esp", 20u)),
            Body(1u, 3u, Key("Base.esp", 10u)) };
        std::array definitions{ Definition(identity, triangles, bodies) };

        NormalizedCollisionSceneProvider first;
        Require(static_cast<bool>(first.Build(definitions)),
            "first owned provider builds");
        triangles.clear();
        bodies.clear();
        definitions[0].identity.worldspace.plugin = "Mutated.esm";
        Require(first.Ready() && first.SceneCount() == 1u,
            "provider owns source vectors and identity");

        std::vector<CollisionTriangle> shuffledTriangles{
            Triangle(1u, 7u, 0.0F), Triangle(2u, 4u, 0.0F) };
        std::vector<NgioBodyMetadata> shuffledBodies{
            Body(1u, 3u, Key("Base.esp", 10u)),
            Body(2u, 4u, Key("Base.esp", 20u)) };
        const auto originalIdentity = Identity(2);
        std::array shuffledDefinitions{ Definition(
            originalIdentity, shuffledTriangles, shuffledBodies) };
        NormalizedCollisionSceneProvider second;
        Require(static_cast<bool>(second.Build(shuffledDefinitions)),
            "shuffled owned provider builds");

        const auto firstQuery = first.QueryRay(originalIdentity, RayRequest());
        const auto secondQuery = second.QueryRay(originalIdentity, RayRequest());
        Require(firstQuery.status == NgioProviderStatus::ready &&
                    secondQuery.status == NgioProviderStatus::ready &&
                    firstQuery.hits.size() == 2u &&
                    secondQuery.hits.size() == firstQuery.hits.size(),
            "owned providers return both deterministic hits");
        for (std::size_t index = 0u; index < firstQuery.hits.size(); ++index) {
            Require(firstQuery.hits[index].bodyId ==
                        secondQuery.hits[index].bodyId &&
                        firstQuery.hits[index].collectorOrder ==
                            secondQuery.hits[index].collectorOrder &&
                        firstQuery.hits[index].fraction ==
                            secondQuery.hits[index].fraction,
                "shuffled input preserves hit fields and order");
        }
        Require(firstQuery.hits[0].bodyId == 1u &&
                    firstQuery.hits[1].bodyId == 2u,
            "ray results are sorted by fraction then stable triangle key");
        Require(firstQuery.bodies.size() == 2u &&
                    firstQuery.bodies[0].bodyId == 1u &&
                    firstQuery.bodies[1].bodyId == 2u,
            "returned body metadata is sorted by body identity");
        const auto* ownedBodyTable = firstQuery.bodies.data();
        const auto* ownedIdentity = firstQuery.reportedIdentity;
        const auto repeatedQuery = first.QueryRay(originalIdentity, RayRequest());
        Require(repeatedQuery.bodies.data() == ownedBodyTable &&
                    repeatedQuery.reportedIdentity == ownedIdentity,
            "ready results borrow the owned body table and scene identity");
        Require(first.QueryHitWorkspaceCapacity() == 4096u,
            "successful build preallocates bounded hit workspace");
    }

    void TestValidationAndBounds()
    {
        const auto identity = Identity(3);
        std::array<CollisionTriangle, 0> emptyTriangles{};
        std::array body{ Body(1u, 1u) };
        std::array first{ Definition(identity, emptyTriangles, body) };
        NormalizedCollisionSceneProvider provider;
        Require(provider.Build(first).status ==
                    NormalizedCollisionProviderStatus::unusedBodyMetadata,
            "orphan body metadata is rejected");

        std::array triangles{ Triangle(1u, 1u, 0.0F) };
        std::array duplicateBodies{ Body(1u, 1u), Body(1u, 2u) };
        first[0] = Definition(identity, triangles, duplicateBodies);
        Require(provider.Build(first).status ==
                    NormalizedCollisionProviderStatus::duplicateBodyIdentity,
            "duplicate body identity is rejected");

        std::array badLayer{ Body(1u, 64u) };
        first[0] = Definition(identity, triangles, badLayer);
        Require(provider.Build(first).status ==
                    NormalizedCollisionProviderStatus::invalidBody,
            "out-of-range body layer is rejected");

        auto nonFinite = Triangle(1u, 1u, 0.0F);
        nonFinite.vertices[0][0] = std::numeric_limits<float>::infinity();
        std::array badTriangle{ nonFinite };
        std::array validBody{ Body(1u, 1u) };
        first[0] = Definition(identity, badTriangle, validBody);
        Require(provider.Build(first).status ==
                    NormalizedCollisionProviderStatus::invalidTriangle,
            "non-finite triangle is rejected");

        std::array duplicateScenes{
            Definition(identity, triangles, validBody),
            Definition(identity, triangles, validBody) };
        Require(provider.Build(duplicateScenes).status ==
                    NormalizedCollisionProviderStatus::duplicateSceneIdentity,
            "duplicate scene identity is rejected");
        Require(!provider.Ready(), "all validation failures reset readiness");

        auto malformedIdentity = identity;
        malformedIdentity.cell.plugin.clear();
        std::array malformedDefinition{
            Definition(malformedIdentity, triangles, validBody) };
        Require(provider.Build(malformedDefinition).status ==
                    NormalizedCollisionProviderStatus::invalidSceneIdentity,
            "malformed scene identity is rejected");

        auto capped = NormalizedCollisionProviderLimits{};
        capped.maximumScenes = 0u;
        first[0] = Definition(identity, triangles, validBody);
        Require(provider.Build(first, capped).status ==
                    NormalizedCollisionProviderStatus::resourceLimit,
            "scene-count cap is enforced");
        capped = {};
        capped.maximumTriangles = 0u;
        Require(provider.Build(first, capped).status ==
                    NormalizedCollisionProviderStatus::resourceLimit,
            "aggregate triangle cap is enforced");
        capped = {};
        capped.maximumBodies = 0u;
        Require(provider.Build(first, capped).status ==
                    NormalizedCollisionProviderStatus::resourceLimit,
            "aggregate body cap is enforced");
        capped = {};
        capped.maximumReturnedBodies = 1u;
        const auto twoBodyTriangles = std::array{
            Triangle(1u, 1u, 0.0F), Triangle(2u, 2u, 1.0F) };
        const auto twoBodyMetadata = std::array{
            Body(1u, 1u), Body(2u, 2u) };
        const auto twoBodyDefinition = Definition(
            identity, twoBodyTriangles, twoBodyMetadata);
        Require(provider.Build(
                        std::span<const NormalizedCollisionSceneDefinition>(
                            &twoBodyDefinition, 1u), capped).status ==
                    NormalizedCollisionProviderStatus::resourceLimit,
            "returned body-table cap is enforced");
        capped = {};
        capped.maximumInputBytes = 1u;
        Require(provider.Build(first, capped).status ==
                    NormalizedCollisionProviderStatus::resourceLimit,
            "aggregate input-byte cap is enforced");
        capped = {};
        capped.maximumQueryHits = 0u;
        Require(provider.Build(first, capped).status ==
                    NormalizedCollisionProviderStatus::resourceLimit,
            "zero query workspace cap is rejected");
        capped = {};
        capped.bvhLimits.leafTriangleCount = 0u;
        Require(provider.Build(first, capped).status ==
                    NormalizedCollisionProviderStatus::resourceLimit,
            "invalid BVH limit is rejected");
        auto oversized = NormalizedCollisionProviderLimits{};
        oversized.maximumQueryHits =
            (std::numeric_limits<std::size_t>::max)();
        Require(provider.Build(first, oversized).status ==
                    NormalizedCollisionProviderStatus::resourceLimit &&
                    !provider.Ready(),
            "oversized query limit is rejected before allocation");

        NormalizedCollisionProviderLimits limits{};
        limits.maximumQueryHits = 1u;
        limits.bvhLimits.maximumTriangles = 8u;
        limits.bvhLimits.maximumNodes = 32u;
        first[0] = Definition(identity, triangles, validBody);
        Require(static_cast<bool>(provider.Build(first, limits)),
            "small bounded provider builds");
        const auto malformedShape = [&] {
            auto request = RayRequest();
            request.shape = static_cast<NgioCastShape>(99u);
            return provider.QueryRay(identity, request);
        }();
        Require(malformedShape.status == NgioProviderStatus::invalidInput &&
                    malformedShape.reportedIdentity != nullptr &&
                    *malformedShape.reportedIdentity == identity,
            "non-ray request is rejected with known identity");
        const auto roundedSpan = [&] {
            auto request = RayRequest();
            // Endpoints are authoritative. This deliberately differs from
            // the redundant positive span, as source-style endpoint
            // subtraction can round at large coordinates.
            request.start[2] = 100000000.0F;
            request.end[2] = 100000008.0F;
            request.verticalSpan = 1.0F;
            return provider.QueryRay(identity, request);
        }();
        Require(roundedSpan.status == NgioProviderStatus::noHit,
            "positive span remains valid when endpoints are authoritative");
        const auto zeroRay = [&] {
            auto request = RayRequest();
            request.end = request.start;
            request.verticalSpan = 1.0F;
            return provider.QueryRay(identity, request);
        }();
        Require(zeroRay.status == NgioProviderStatus::invalidInput,
            "zero-length endpoint ray is rejected");
        std::vector<CollisionTriangle> twoTriangles(
            triangles.begin(), triangles.end());
        twoTriangles.push_back(Triangle(1u, 2u, 2.0F));
        const auto twoTriangleDefinition = Definition(
            identity, twoTriangles, validBody);
        Require(static_cast<bool>(provider.Build(
                        std::span<const NormalizedCollisionSceneDefinition>(
                            &twoTriangleDefinition, 1u),
                        limits)),
            "bounded provider accepts geometry before query output cap");
        const auto tooMany = provider.QueryRay(identity, RayRequest());
        Require(tooMany.status == NgioProviderStatus::unsupported &&
                    tooMany.hits.empty() && tooMany.bodies.empty(),
            "query workspace overflow is explicit and not truncated");
    }

    void TestUnsupportedOperationsAndIdentityRouting()
    {
        const auto owner = Identity(10);
        const auto active = Identity(11);
        std::array<CollisionTriangle, 0> noTriangles{};
        std::array<NgioBodyMetadata, 0> noBodies{};
        std::array definitions{
            Definition(owner, noTriangles, noBodies),
            Definition(active, noTriangles, noBodies) };
        NormalizedCollisionSceneProvider provider;
        Require(static_cast<bool>(provider.Build(definitions)),
            "owner and active scenes build");
        auto unsupportedBox = NgioCastRequest{};
        unsupportedBox.shape = NgioCastShape::box;
        const auto phantom = provider.QueryPhantom(owner, unsupportedBox);
        Require(phantom.status == NgioProviderStatus::unsupported &&
                    phantom.reportedIdentity != nullptr &&
                    *phantom.reportedIdentity == owner,
            "box phantom query is explicit unsupported for known owner");
        std::array hitTriangles{ Triangle(1u, 1u, 0.0F) };
        std::array hitBodies{ Body(1u, 0u) };
        const std::array hitDefinitions{ Definition(owner, hitTriangles,
            hitBodies) };
        Require(static_cast<bool>(provider.Build(hitDefinitions)),
            "capsule scene builds");
        const auto capsule = provider.QueryPhantom(owner, CapsuleRequest());
        Require(capsule.status == NgioProviderStatus::ready &&
                    capsule.hits.size() == 1u && capsule.hits[0].bodyId == 1u &&
                    capsule.hits[0].collectorOrder == 1u &&
                    capsule.narrowPhaseCandidateCount == 1u &&
                    capsule.hits[0].geometryKind ==
                        NgioHitGeometryKind::phantomBodyPair,
                "capsule phantom returns a pair-only body hit");
        Require(capsule.hits[0].fraction == 0.0F &&
                    capsule.hits[0].position == std::array<float, 3>{} &&
                    capsule.hits[0].normal == std::array<float, 3>{},
                "pair-only phantom does not invent contact geometry");
        auto independentSpan = CapsuleRequest();
        independentSpan.verticalSpan = 3.0F;
        independentSpan.halfExtents[2] = 1.5F;
        const auto independentSpanQuery = provider.QueryPhantom(
            owner, independentSpan);
        Require(independentSpanQuery.status == NgioProviderStatus::ready &&
                    independentSpanQuery.hits.size() == 1u,
            "endpoint-authoritative capsule accepts a redundant rounded span");
        auto separated = CapsuleRequest(2.0F, 3.0F, 0.1F);
        const auto noHit = provider.QueryPhantom(owner, separated);
        Require(noHit.status == NgioProviderStatus::noHit,
            "capsule phantom separated from triangle returns no-hit");
        Require(noHit.narrowPhaseCandidateCount == 0u,
            "capsule broad phase reports zero narrow-phase candidates on separation");
        const auto texture = provider.SampleLandscapeTexture(
            owner, { 0.0F, 0.0F, 0.0F });
        Require(texture.status == NgioProviderStatus::unsupported &&
                    texture.reportedIdentity != nullptr &&
                    *texture.reportedIdentity == owner,
            "texture sampling is explicit unsupported for known owner");
        const auto visual = provider.ClassifyNearestVisualShape(
            active, 1u, { 0.0F, 0.0F, 0.0F });
        Require(visual.status == NgioProviderStatus::unsupported,
            "visual classification is explicit unsupported");
        const auto unknownVisual = provider.ClassifyNearestVisualShape(
            Identity(99), 1u, { 0.0F, 0.0F, 0.0F });
        Require(unknownVisual.status == NgioProviderStatus::unsupported,
            "unknown visual scene does not become empty scene");
    }

    void TestExactAreaAdmissionAndRayEndpointIntegration()
    {
        const auto identity = Identity(14);
        auto triangle = Triangle(1u, 1u, 0.0F);
        triangle.vertices = { CollisionVec3{ 0x1p100F, 0x1p100F, 0.0F },
            CollisionVec3{}, CollisionVec3{ 1.0F, 0.0F, 0.0F } };
        triangle.bounds = { {}, { 0x1p100F, 0x1p100F, 0.0F } };
        std::array triangles{ triangle };
        std::array bodies{ Body(1u, 0u) };
        const std::array definitions{ Definition(identity, triangles, bodies) };
        NormalizedCollisionSceneProvider provider;
        Require(static_cast<bool>(provider.Build(definitions)),
            "provider admits a nonzero-area triangle whose binary64 normal collapsed");
        auto ray = RayRequest(-1.0F, 1.0F);
        ray.start[0] = ray.end[0] = 0.5F;
        const auto rayHit = provider.QueryRay(identity, ray);
        Require(rayHit.status == NgioProviderStatus::ready && rayHit.hits.size() == 1u &&
                    rayHit.hits[0].fraction == 0.5F,
            "newly admitted exact-area geometry has a correct ray contact");
        auto capsule = CapsuleRequest(-1.0F, 1.0F, 0.125F);
        capsule.start[0] = capsule.end[0] = 0.5F;
        const auto capsuleHit = provider.QueryPhantom(identity, capsule);
        Require(capsuleHit.status == NgioProviderStatus::ready && capsuleHit.hits.size() == 1u,
            "newly admitted exact-area geometry has a capsule body pair");

        triangles[0].vertices = { CollisionVec3{}, CollisionVec3{ 0, 1, 0 }, CollisionVec3{ -1, 0, 0 } };
        triangles[0].bounds = { { -1, 0, 0 }, { 0, 1, 0 } };
        Require(static_cast<bool>(provider.Build(definitions)), "vertex endpoint scene builds");
        ray.start = { -49, -1, 1 };
        ray.end = {};
        const auto endpoint = provider.QueryRay(identity, ray);
        Require(endpoint.status == NgioProviderStatus::ready && endpoint.hits.size() == 1u &&
                    endpoint.hits[0].fraction == 1.0F && endpoint.hits[0].position == ray.end,
            "provider retains an inclusive vertex endpoint through conservative slabs");
    }

    void TestCapsulePairDedupOrderingAndOverflow()
    {
        const auto identity = Identity(12);
        std::array triangles{
            Triangle(2u, 2u, 0.0F), Triangle(1u, 8u, 0.0F),
            Triangle(2u, 1u, 0.0F) };
        std::array bodies{ Body(2u, 0u), Body(1u, 0u) };
        const std::array definitions{ Definition(identity, triangles, bodies) };
        NormalizedCollisionSceneProvider provider;
        Require(static_cast<bool>(provider.Build(definitions)),
            "multi-body capsule scene builds");
        const auto first = provider.QueryPhantom(identity, CapsuleRequest());
        Require(first.status == NgioProviderStatus::ready &&
                    first.hits.size() == 2u && first.hits[0].bodyId == 1u &&
                    first.hits[1].bodyId == 2u &&
                    first.narrowPhaseCandidateCount == 3u &&
                    first.hits[0].geometryKind ==
                        NgioHitGeometryKind::phantomBodyPair &&
                    first.hits[1].collectorOrder == 2u,
                "phantom pairs are deduplicated and sorted by stable body ID");
        const auto second = provider.QueryPhantom(identity, CapsuleRequest());
        Require(second.status == NgioProviderStatus::ready &&
                    second.hits.size() == first.hits.size() &&
                    second.hits[0].bodyId == first.hits[0].bodyId &&
                    second.hits[1].bodyId == first.hits[1].bodyId,
                "repeated phantom workspace results are deterministic");

        NormalizedCollisionProviderLimits capped{};
        capped.maximumQueryHits = 1u;
        NormalizedCollisionSceneProvider limited;
        Require(static_cast<bool>(limited.Build(definitions, capped)),
            "capped multi-body capsule scene builds");
        const auto overflow = limited.QueryPhantom(identity, CapsuleRequest());
        Require(overflow.status == NgioProviderStatus::unsupported &&
                    overflow.hits.empty() && overflow.bodies.empty(),
                "phantom pair overflow fails without partial results");
    }

    void TestCapsuleExactBoundaryIntegration()
    {
        const auto identity = Identity(13);
        auto thin = Triangle(1u, 1u, 0.0F);
        thin.vertices = { CollisionVec3{ 0.0F, 0.0F, 0.0F },
            CollisionVec3{ 32768.0F, 1.0F, 0.0F },
            CollisionVec3{ 65536.0F, 2.0F + 0x1p-20F, 0.0F } };
        thin.bounds = { {}, { 65536.0F, 2.0F + 0x1p-20F, 0.0F } };
        std::array triangles{ thin };
        std::array bodies{ Body(1u, 0u) };
        const std::array definitions{ Definition(identity, triangles, bodies) };
        NormalizedCollisionSceneProvider provider;
        Require(static_cast<bool>(provider.Build(definitions)), "thin crossing scene builds");
        auto crossing = CapsuleRequest(-1.0F, 1.0F, 0x1p-20F);
        crossing.start = { -32768.0F, -1.0F - 0x1p-10F, 0.0F };
        crossing.end = { 98304.0F, 3.0F + 0x1p-11F, 0.0F };
        const auto crossingHit = provider.QueryPhantom(identity, crossing);
        Require(crossingHit.status == NgioProviderStatus::ready && crossingHit.hits.size() == 1u &&
                    crossingHit.hits[0].bodyId == 1u && crossingHit.narrowPhaseCandidateCount == 1u,
            "BVH and filtered capsule kernel retain nearly parallel coplanar crossing");

        constexpr float length = 234.382537841796875F;
        constexpr float radius = 33.0634765625F;
        triangles[0].vertices = { CollisionVec3{}, CollisionVec3{ length, 0.0F, 0.0F },
            CollisionVec3{ 0.0F, length, 0.0F } };
        triangles[0].bounds = { {}, { length, length, 0.0F } };
        Require(static_cast<bool>(provider.Build(definitions)), "nonintegral tangent scene builds");
        auto tangent = CapsuleRequest(-1.0F, 1.0F, radius);
        tangent.start = { 46.876506805419921875F, 46.876506805419921875F, radius };
        tangent.end = { 70.31475830078125F, 70.31475830078125F, radius };
        const auto tangentHit = provider.QueryPhantom(identity, tangent);
        Require(tangentHit.status == NgioProviderStatus::ready && tangentHit.hits.size() == 1u,
            "provider keeps the exact inclusive nonintegral face tangent");
        tangent.capsuleRadius = std::nextafter(radius, 0.0F);
        tangent.halfExtents[0] = tangent.halfExtents[1] = tangent.capsuleRadius;
        const auto separated = provider.QueryPhantom(identity, tangent);
        Require(separated.status == NgioProviderStatus::noHit && separated.hits.empty(),
            "provider rejects one binary32 radius step below exact tangency");
    }

    NgioCollisionSettings RaySettings()
    {
        auto settings = NgioCollisionSettings::WithProjectWaterModes();
        settings.rayCastEnabled = true;
        settings.rayCastMode = NgioRayCastMode::legacyRay;
        settings.endpointPolicy = NgioEndpointPolicy::inclusiveNormalized;
        settings.backfacePolicy = NgioBackfacePolicy::providerResolved;
        settings.rayDepth = 1.0F;
        settings.rayHeight = 1.0F;
        settings.textureWidth = 0.0F;
        settings.widthMultiplier = 1.0F;
        settings.collisionLayerMask = ~std::uint64_t{ 0u };
        return settings;
    }

    GrassSceneCandidate Candidate(const FormKey& grass)
    {
        GrassSceneCandidate candidate{};
        candidate.grass = &grass;
        candidate.terrainPosition = { 0.25F, 0.25F, 0.0F };
        candidate.terrainNormal = { 0.0F, 0.0F, 1.0F };
        candidate.minimumSlopeDegrees = 0u;
        candidate.maximumSlopeDegrees = 90u;
        return candidate;
    }

    void TestNgioRayIntegration()
    {
        const auto owner = Identity(20);
        const auto active = Identity(21);
        std::array hitTriangles{ Triangle(7u, 1u, 0.0F) };
        std::array hitBodies{ Body(7u, 5u, Key("Base.esp", 7u)) };
        std::array<CollisionTriangle, 0> emptyTriangles{};
        std::array<NgioBodyMetadata, 0> emptyBodies{};
        std::array definitions{
            Definition(owner, emptyTriangles, emptyBodies),
            Definition(active, hitTriangles, hitBodies) };
        NormalizedCollisionSceneProvider provider;
        Require(static_cast<bool>(provider.Build(definitions)),
            "integration scenes build");
        const FormKey grass = Key("Grass.esp", 8u);
        NgioCollisionSceneQuery query(
            owner, active, &provider, RaySettings());
        const auto rejected = query.Evaluate(Candidate(grass));
        Require(rejected.status == GrassSceneQueryStatus::rejected,
            "legacy normalized ray hit rejects candidate");

        std::array ignoredBase{ Key("Base.esp", 7u) };
        auto ignoredSettings = RaySettings();
        ignoredSettings.ignoredBases = ignoredBase;
        NgioCollisionSceneQuery ignoredQuery(
            owner, active, &provider, ignoredSettings);
        const auto accepted = ignoredQuery.Evaluate(Candidate(grass));
        Require(accepted.status == GrassSceneQueryStatus::accepted,
            "ignored base filters normalized ray hit");

        auto layerSettings = RaySettings();
        layerSettings.collisionLayerMask = std::uint64_t{ 1u } << 1u;
        NgioCollisionSceneQuery layerQuery(
            owner, active, &provider, layerSettings);
        const auto layerAccepted = layerQuery.Evaluate(Candidate(grass));
        Require(layerAccepted.status == GrassSceneQueryStatus::accepted,
            "collision layer mask filters normalized ray hit");

        std::array activeEmptyDefinitions{
            Definition(owner, emptyTriangles, emptyBodies),
            Definition(active, emptyTriangles, emptyBodies) };
        NormalizedCollisionSceneProvider emptyProvider;
        Require(static_cast<bool>(emptyProvider.Build(activeEmptyDefinitions)),
            "empty integration scenes build");
        NgioCollisionSceneQuery emptyQuery(
            owner, active, &emptyProvider, RaySettings());
        const auto noHit = emptyQuery.Evaluate(Candidate(grass));
        Require(noHit.status == GrassSceneQueryStatus::accepted,
            "known empty active scene accepts no-hit candidate");

        auto phantomSettings = RaySettings();
        phantomSettings.rayCastMode = NgioRayCastMode::capsule;
        NgioCollisionSceneQuery phantomQuery(
            owner, active, &provider, phantomSettings);
        const auto phantomAccepted = phantomQuery.Evaluate(Candidate(grass));
        Require(phantomAccepted.status == GrassSceneQueryStatus::accepted,
            "capsule phantom no-hit accepts at normalized provider");
    }

    void TestBinary32EndpointAuthoritativeCapsuleIntegration()
    {
        const auto owner = Identity(22);
        const auto active = Identity(23);
        constexpr float z = 4.4666357F;
        constexpr float depth = 6.4542613F;
        constexpr float height = 5.5946178F;
        const auto start = z - depth;
        const auto end = z + height;
        const auto span = depth + height;
        Require(static_cast<double>(end) - static_cast<double>(start) !=
                    static_cast<double>(span),
            "binary32 regression values preserve the independent span rounding");

        std::array ownerTriangles{ Triangle(7u, 1u, z) };
        std::array ownerBodies{ Body(7u, 5u, Key("Base.esp", 7u)) };
        std::array<CollisionTriangle, 0> activeTriangles{};
        std::array<NgioBodyMetadata, 0> activeBodies{};
        std::array definitions{
            Definition(owner, ownerTriangles, ownerBodies),
            Definition(active, activeTriangles, activeBodies) };
        NormalizedCollisionSceneProvider provider;
        Require(static_cast<bool>(provider.Build(definitions)),
            "binary32 endpoint regression scene builds");

        const FormKey grass = Key("Grass.esp", 9u);
        auto settings = RaySettings();
        settings.rayCastMode = NgioRayCastMode::capsule;
        settings.rayDepth = depth;
        settings.rayHeight = height;
        NgioCollisionSceneQuery query(owner, active, &provider, settings);
        auto candidate = Candidate(grass);
        candidate.terrainPosition[2] = z;
        const auto result = query.Evaluate(candidate);
        Require(result.status == GrassSceneQueryStatus::rejected,
            "endpoint-authoritative binary32 capsule reaches provider overlap");
    }

    void TestRepeatedQueries()
    {
        const auto identity = Identity(30);
        std::array triangles{
            Triangle(1u, 1u, 0.0F), Triangle(2u, 2u, 1.0F) };
        std::array bodies{ Body(2u, 2u), Body(1u, 1u) };
        std::array definitions{ Definition(identity, triangles, bodies) };
        NormalizedCollisionSceneProvider provider;
        Require(static_cast<bool>(provider.Build(definitions)),
            "stress provider builds");
        const auto hitsCapacity = provider.QueryHitWorkspaceCapacity();
        for (std::size_t iteration = 0u; iteration < 2000u; ++iteration) {
            const auto result = provider.QueryRay(identity, RayRequest());
            Require(result.status == NgioProviderStatus::ready &&
                        result.hits.size() == 2u &&
                        result.hits[0].collectorOrder == 1u &&
                        result.hits[1].collectorOrder == 2u,
                "repeated query remains deterministic");
        }
        Require(provider.QueryHitWorkspaceCapacity() == hitsCapacity,
            "repeated queries do not grow bounded workspace");
    }
}

int main()
{
    TestBuildStatesAndExplicitEmpty();
    TestOwnershipAndDeterminism();
    TestValidationAndBounds();
    TestUnsupportedOperationsAndIdentityRouting();
    TestCapsulePairDedupOrderingAndOverflow();
    TestExactAreaAdmissionAndRayEndpointIntegration();
    TestCapsuleExactBoundaryIntegration();
    TestNgioRayIntegration();
    TestBinary32EndpointAuthoritativeCapsuleIntegration();
    TestRepeatedQueries();
    std::cout << "normalized collision scene provider tests passed\n";
}
