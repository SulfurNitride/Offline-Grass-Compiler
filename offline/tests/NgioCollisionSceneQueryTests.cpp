#include "ogc/NgioCollisionSceneQuery.h"
#include "ogc/NgioCollisionConfig.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
    using namespace ogc;

    void Require(bool condition, const char* message)
    {
        if (!condition) {
            throw std::runtime_error(message);
        }
    }

    FormKey Key(std::string plugin, std::uint32_t id)
    {
        return { std::move(plugin), id };
    }

    constexpr std::uint32_t Type(std::string_view value) noexcept
    {
        return static_cast<std::uint32_t>(value[0]) |
            (static_cast<std::uint32_t>(value[1]) << 8u) |
            (static_cast<std::uint32_t>(value[2]) << 16u) |
            (static_cast<std::uint32_t>(value[3]) << 24u);
    }

    GrassSceneCellIdentity Identity(std::int32_t x)
    {
        return { Key("World.esm", 1u), Key("Cell.esp", 2u), { x, -x } };
    }

    GrassSceneCandidate Candidate(const FormKey& grass)
    {
        GrassSceneCandidate candidate{};
        candidate.grass = &grass;
        candidate.terrainPosition = { 10.0F, 20.0F, 0.0F };
        candidate.terrainNormal = { 0.0F, 0.0F, 1.0F };
        candidate.minimumSlopeDegrees = 0u;
        candidate.maximumSlopeDegrees = 90u;
        return candidate;
    }

    struct Batch
    {
        NgioProviderStatus status{ NgioProviderStatus::noHit };
        std::vector<NgioRawHit> hits;
        std::vector<NgioBodyMetadata> bodies;
        std::string error;
    };

    class Fixture final : public NgioCollisionSceneProvider
    {
    public:
        GrassSceneCellIdentity owner = Identity(1);
        GrassSceneCellIdentity active = Identity(2);
        Batch ordinaryRay;
        mutable Batch ordinaryPhantom;
        Batch upward;
        std::array<Batch, 4> supports;
        Batch falseCliff;
        Batch texture;
        NgioProviderStatus availabilityStatus{ NgioProviderStatus::ready };
        NgioProviderStatus textureStatus{ NgioProviderStatus::ready };
        NgioProviderStatus visualStatus{ NgioProviderStatus::ready };
        std::string visualBaseName;
        std::string visualName{ "shape" };
        bool visualPresent{ true };
        bool mismatchAvailability{};
        GrassSceneCellIdentity mismatchIdentity = Identity(99);
        mutable std::size_t ordinaryRayCalls{};
        mutable std::size_t phantomCalls{};
        mutable std::size_t rayCalls{};
        mutable std::vector<std::array<float, 3>> texturePositions;
        mutable std::vector<GrassSceneCellIdentity> queriedScenes;
        mutable std::vector<NgioCastRequest> castRequests;
        mutable std::vector<std::pair<std::uint64_t, std::array<float, 3>>>
            visualCalls;

        [[nodiscard]] NgioSceneAvailabilityResult CheckScene(
            const GrassSceneCellIdentity& identity) const override
        {
            queriedScenes.push_back(identity);
            return { availabilityStatus,
                mismatchAvailability ? &mismatchIdentity : OwnedIdentity(identity),
                availabilityStatus == NgioProviderStatus::ready ? "" :
                    "fixture scene unavailable" };
        }

        [[nodiscard]] NgioTextureSampleResult SampleLandscapeTexture(
            const GrassSceneCellIdentity& identity,
            const std::array<float, 3>& position) const override
        {
            texturePositions.push_back(position);
            if (textureStatus != NgioProviderStatus::ready) {
                return { textureStatus, OwnedIdentity(identity), {},
                    "fixture texture failure" };
            }
            std::optional<FormKey> textureKey;
            if (!texture.bodies.empty() && texture.bodies.front().base) {
                textureKey = texture.bodies.front().base;
            } else {
                textureKey = Key("Landscape.esm", 3u);
            }
            return { NgioProviderStatus::ready, OwnedIdentity(identity),
                std::move(textureKey), {} };
        }

        [[nodiscard]] NgioHitBatchResult QueryRay(
            const GrassSceneCellIdentity& identity,
            const NgioCastRequest& request) const override
        {
            ++rayCalls;
            castRequests.push_back(request);
            const Batch* selected = &ordinaryRay;
            const float verticalLength = request.end[2] - request.start[2];
            if (std::fabs(verticalLength - 600.0F) < 0.0001F) {
                selected = &upward;
            } else if (request.start[0] != 10.0F ||
                       request.start[1] != 20.0F) {
                const float dx = request.start[0] - 10.0F;
                const float dy = request.start[1] - 20.0F;
                const std::size_t index = dx > 0.0F ? 0u :
                    dx < 0.0F ? 1u : dy > 0.0F ? 2u : 3u;
                selected = &supports[index];
            } else if (ordinaryRayCalls++ > 0u) {
                selected = &falseCliff;
            }
            return MakeBatch(identity, *selected);
        }

        [[nodiscard]] NgioHitBatchResult QueryPhantom(
            const GrassSceneCellIdentity& identity,
            const NgioCastRequest& request) const override
        {
            ++phantomCalls;
            castRequests.push_back(request);
            for (auto& hit : ordinaryPhantom.hits) {
                hit.geometryKind = NgioHitGeometryKind::phantomBodyPair;
            }
            return MakeBatch(identity, ordinaryPhantom);
        }

        [[nodiscard]] NgioVisualShapeResult ClassifyNearestVisualShape(
            const GrassSceneCellIdentity&,
            std::uint64_t bodyId,
            const std::array<float, 3>& point) const override
        {
            visualCalls.emplace_back(bodyId, point);
            if (visualStatus != NgioProviderStatus::ready) {
                return { visualStatus, {}, {}, false, "fixture visual failure" };
            }
            if (!visualPresent) {
                return { NgioProviderStatus::ready, visualBaseName, {}, false, {} };
            }
            return { NgioProviderStatus::ready, visualBaseName, visualName,
                visualPresent, {} };
        }

    private:
        [[nodiscard]] const GrassSceneCellIdentity* OwnedIdentity(
            const GrassSceneCellIdentity& identity) const noexcept
        {
            if (identity == owner) {
                return &owner;
            }
            if (identity == active) {
                return &active;
            }
            if (identity == mismatchIdentity) {
                return &mismatchIdentity;
            }
            return nullptr;
        }

        [[nodiscard]] NgioHitBatchResult MakeBatch(
            const GrassSceneCellIdentity& identity,
            const Batch& batch) const
        {
            return { batch.status, OwnedIdentity(identity), batch.hits, batch.bodies,
                batch.error };
        }
    };

    NgioRawHit Hit(
        std::uint64_t body,
        std::uint64_t order,
        float fraction,
        float z,
        std::array<float, 3> normal = { 0.0F, 0.0F, 1.0F })
    {
        return { body, order, fraction, { 10.0F, 20.0F, z }, normal };
    }

    NgioBodyMetadata Body(
        std::uint64_t id,
        const FormKey& base,
        std::uint8_t layer = 0u)
    {
        return { id, layer, Key("Ref.esp", static_cast<std::uint32_t>(id)), base };
    }

    void AddHit(Batch& batch, const NgioRawHit& hit, const NgioBodyMetadata& body)
    {
        batch.status = NgioProviderStatus::ready;
        batch.hits.push_back(hit);
        const auto found = std::any_of(batch.bodies.begin(), batch.bodies.end(),
            [&body](const NgioBodyMetadata& existing) {
                return existing.bodyId == body.bodyId;
            });
        if (!found) {
            batch.bodies.push_back(body);
            std::sort(batch.bodies.begin(), batch.bodies.end(),
                [](const auto& left, const auto& right) {
                    return left.bodyId < right.bodyId;
                });
        }
    }

    NgioCollisionSettings RaySettings()
    {
        auto settings = NgioCollisionSettings::WithProjectWaterModes();
        settings.rayCastEnabled = true;
        settings.rayCastMode = NgioRayCastMode::legacyRay;
        settings.endpointPolicy = NgioEndpointPolicy::inclusiveNormalized;
        settings.backfacePolicy = NgioBackfacePolicy::providerResolved;
        settings.rayDepth = 20.0F;
        settings.rayHeight = 20.0F;
        settings.widthMultiplier = 1.0F;
        settings.collisionLayerMask = ~std::uint64_t{};
        return settings;
    }

    void TestValidationAndIgnoredGrass()
    {
        Fixture noOpFixture;
        const auto noOpGrass = Key("Grass.esp", 5u);
        NgioCollisionSceneQuery noOpQuery(
            noOpFixture.owner, noOpFixture.active, nullptr, {});
        const auto noOp = noOpQuery.Evaluate(Candidate(noOpGrass));
        Require(noOp.status == GrassSceneQueryStatus::accepted,
            "disabled collision/cliffs must be an explicit no-op");

        Fixture fixture;
        const auto grass = Key("Grass.esp", 4u);
        auto candidate = Candidate(grass);
        auto settings = RaySettings();
        settings.rayCastEnabled = false;
        settings.ignoredGrass = std::span<const FormKey>(&grass, 1u);
        NgioCollisionSceneQuery query(fixture.owner, fixture.active, &fixture, settings);
        const auto ignored = query.Evaluate(candidate);
        Require(ignored.status == GrassSceneQueryStatus::accepted,
            "ignored GRAS must accept before provider access");
        Require(fixture.queriedScenes.empty(), "ignored GRAS queried a scene");

        settings.ignoredGrass = {};
        settings.rayCastEnabled = true;
        settings.rayCastMode = NgioRayCastMode::unknown;
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto unknownMode = query.Evaluate(candidate);
        Require(unknownMode.status == GrassSceneQueryStatus::unsupported,
            "unresolved ray mode must fail closed");

        settings.rayCastEnabled = false;
        settings.cliffsEnabled = true;
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto asymmetric = query.Evaluate(candidate);
        Require(asymmetric.status == GrassSceneQueryStatus::unsupported,
            "ray-disabled plus cliffs-enabled must fail closed");

        settings.cliffsEnabled = false;
        settings.rayCastMode = static_cast<NgioRayCastMode>(99u);
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto invalidMode = query.Evaluate(candidate);
        Require(invalidMode.status == GrassSceneQueryStatus::unsupported,
            "invalid ray mode must fail closed");

        settings.rayCastMode = NgioRayCastMode::legacyRay;
        candidate.maximumSlopeDegrees = 91u;
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto invalidSlope = query.Evaluate(candidate);
        Require(invalidSlope.status == GrassSceneQueryStatus::unsupported,
            "slope bytes above 90 degrees must fail closed");
        candidate.maximumSlopeDegrees = 90u;

        settings.rayCastEnabled = true;
        settings.rayCastMode = NgioRayCastMode::legacyRay;
        settings.endpointPolicy = NgioEndpointPolicy::unknown;
        settings.backfacePolicy = NgioBackfacePolicy::unknown;
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto unresolvedPolicy = query.Evaluate(candidate);
        Require(unresolvedPolicy.status == GrassSceneQueryStatus::unsupported,
            "unresolved endpoint/backface semantics must fail closed");
    }

    NgioCollisionConfigBindingResult BoundQuerySettings(
        std::string_view ignoredGrass,
        std::string_view ignoredBase,
        std::string_view cliffs,
        bool cliffsEnabled)
    {
        const std::string text =
            "[RayCastConfig]\n"
            "Ray-cast-enabled=true\n"
            "Ray-cast-height=150\n"
            "Ray-cast-depth=5\n"
            "Ray-cast-collision-layers=0\n";
        auto fullText = text + "Ray-cast-ignore-forms=" +
            std::string(ignoredBase) + "\nRay-cast-texture-forms=\n" +
            "Ray-cast-ignore-grass-forms=" + std::string(ignoredGrass) +
            "\nRay-cast-texture-width=5\nGrass-cliffs-enabled=" +
            (cliffsEnabled ? "true" : "false") +
            "\nGrass-cliffs-forms=" + std::string(cliffs) +
            "\nRay-cast-mode=1\nRay-cast-width=0\n"
            "Ray-cast-width-multiplier=0.3\n";
        const auto config = ResolveNgioCollisionConfig({
            "bound-query.ini", fullText });
        Require(static_cast<bool>(config), "bound query config resolves");
        std::array headers{
            PluginHeader{ "Fixture.esm", PluginStyle::full, {} },
        };
        std::array indexes{ PluginIndex{} };
        indexes[0].records.push_back({ Type("GRAS"), 4u, 0u });
        indexes[0].records.push_back({ Type("STAT"), 10u, 0u });
        indexes[0].records.push_back({ Type("STAT"), 20u, 0u });
        const auto resolver = FormIdResolver::Create(headers);
        Require(static_cast<bool>(resolver), "bound query resolver creates");
        const std::array winners{
            ResolvedRecord{ { "fixture.esm", 4u }, 0u, 0u, false },
            ResolvedRecord{ { "fixture.esm", 10u }, 0u, 1u, false },
            ResolvedRecord{ { "fixture.esm", 20u }, 0u, 2u, false },
        };
        const auto winning = WinningRecordIndex::Create(
            winners, indexes, resolver.value);
        Require(static_cast<bool>(winning), "bound query winning index creates");
        return BindNgioCollisionConfig(
            config.value, headers, resolver.value, winning.value);
    }

    void TestBoundSettingsReachSceneQuery()
    {
        const auto grass = Key("fixture.esm", 4u);
        const auto base = Key("fixture.esm", 10u);
        const auto cliff = Key("fixture.esm", 20u);

        auto ignoredGrass = BoundQuerySettings("4:FIXTURE.ESM", {}, {}, false);
        Require(static_cast<bool>(ignoredGrass),
            "bound ignored-grass query settings create");
        auto ignoredGrassOwner = std::move(*ignoredGrass.value);
        Fixture ignoredGrassFixture;
        auto ignoredGrassQuery = NgioCollisionSceneQuery(
            ignoredGrassFixture.owner, ignoredGrassFixture.active,
            &ignoredGrassFixture, ignoredGrassOwner.View());
        Require(ignoredGrassQuery.Evaluate(Candidate(grass)).status ==
                    GrassSceneQueryStatus::accepted &&
                ignoredGrassFixture.queriedScenes.empty(),
            "bound ignored-grass setting skips provider querying");

        auto ignoredBase = BoundQuerySettings({}, "A:fixture.esm", {}, false);
        Require(static_cast<bool>(ignoredBase),
            "bound ignored-base query settings create");
        auto ignoredBaseOwner = std::move(*ignoredBase.value);
        Fixture ignoredBaseFixture;
        AddHit(ignoredBaseFixture.ordinaryPhantom,
            Hit(1u, 1u, 0.2F, 2.0F), Body(1u, base));
        auto baseCandidate = Candidate(grass);
        baseCandidate.objectBounds = GrassObjectBounds{
            { -10, -10, 0 }, { 10, 10, 1 } };
        auto ignoredBaseQuery = NgioCollisionSceneQuery(
            ignoredBaseFixture.owner, ignoredBaseFixture.active,
            &ignoredBaseFixture, ignoredBaseOwner.View());
        Require(ignoredBaseQuery.Evaluate(baseCandidate).status ==
                    GrassSceneQueryStatus::accepted &&
                ignoredBaseFixture.phantomCalls == 1u,
            "bound ignored-base setting filters an otherwise rejecting pair");

        auto boundCliff = BoundQuerySettings({}, {}, "14:fixture.esm", true);
        Require(static_cast<bool>(boundCliff),
            "bound cliff query settings create");
        auto boundCliffOwner = std::move(*boundCliff.value);
        Fixture cliffFixture;
        AddHit(cliffFixture.ordinaryPhantom,
            Hit(1u, 1u, 0.2F, 2.0F), Body(1u, cliff));
        AddHit(cliffFixture.upward,
            Hit(1u, 1u, 0.2F, 100.0F, { 0.0F, 0.0F, -1.0F }), Body(1u, cliff));
        for (auto& support : cliffFixture.supports) {
            AddHit(support, Hit(1u, 1u, 0.4F, 100.0F), Body(1u, cliff));
        }
        auto cliffQuery = NgioCollisionSceneQuery(
            cliffFixture.owner, cliffFixture.active, &cliffFixture,
            boundCliffOwner.View());
        const auto cliffResult = cliffQuery.Evaluate(Candidate(grass));
        Require(cliffResult.status == GrassSceneQueryStatus::relocated &&
                cliffFixture.phantomCalls == 1u && cliffFixture.rayCalls == 5u,
            "bound cliff setting reaches upward and support-ray routing");
    }

    void TestTextureOrderAndSceneRoles()
    {
        Fixture fixture;
        const auto grass = Key("Grass.esp", 4u);
        const auto ignoredTexture = Key("Landscape.esm", 9u);
        std::array<FormKey, 1> ignored{ ignoredTexture };
        auto settings = RaySettings();
        settings.rayCastMode = NgioRayCastMode::capsule;
        settings.textureWidth = 2.0F;
        settings.ignoredTextures = ignored;
        fixture.texture.bodies.push_back(Body(1u, Key("Landscape.esm", 3u)));
        fixture.ordinaryPhantom.status = NgioProviderStatus::noHit;
        auto candidate = Candidate(grass);
        candidate.objectBounds = GrassObjectBounds{ { -50, -100, 0 }, { 50, 100, 1 } };
        NgioCollisionSceneQuery query(fixture.owner, fixture.active, &fixture, settings);
        const auto phantom = query.Evaluate(candidate);
        Require(phantom.status == GrassSceneQueryStatus::accepted,
            "phantom no-hit should accept");
        Require(fixture.texturePositions.size() == 5u,
            "positive texture width must sample center then four cross points");
        Require(fixture.phantomCalls == 1u && fixture.queriedScenes.back() == fixture.owner,
            "phantom query must use the owner CELL");
        Require(fixture.texturePositions[0] == candidate.terrainPosition,
            "texture center must be sampled first");

        fixture = Fixture{};
        fixture.textureStatus = NgioProviderStatus::noHit;
        fixture.ordinaryPhantom.status = NgioProviderStatus::noHit;
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto noTexture = query.Evaluate(candidate);
        Require(noTexture.status == GrassSceneQueryStatus::accepted,
            "legitimate landscape texture no-result must accept");

        fixture.texturePositions.clear();
        fixture.ordinaryRay.status = NgioProviderStatus::noHit;
        settings.rayCastMode = NgioRayCastMode::legacyRay;
        settings.ignoredTextures = {};
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto ray = query.Evaluate(candidate);
        Require(ray.status == GrassSceneQueryStatus::accepted,
            "legacy ray no-hit should accept");
        Require(fixture.rayCalls == 1u && fixture.queriedScenes.back() == fixture.active,
            "legacy ray must use the active CELL");
    }

    void TestReductionAndFiltering()
    {
        Fixture fixture;
        const auto grass = Key("Grass.esp", 4u);
        const auto baseA = Key("Base.esp", 10u);
        const auto baseB = Key("Base.esp", 11u);
        AddHit(fixture.ordinaryRay, Hit(1u, 1u, 0.5F, 5.0F), Body(1u, baseA));
        AddHit(fixture.ordinaryRay, Hit(2u, 2u, 0.5F, 8.0F), Body(2u, baseB));
        auto settings = RaySettings();
        settings.rayCastMode = NgioRayCastMode::legacyRay;
        NgioCollisionSceneQuery query(fixture.owner, fixture.active, &fixture, settings);
        const auto result = query.Evaluate(Candidate(grass));
        Require(result.status == GrassSceneQueryStatus::rejected,
            "retained collision must reject");

        fixture = Fixture{};
        AddHit(fixture.ordinaryRay, Hit(1u, 1u, 0.1F, 5.0F), Body(1u, baseA, 3u));
        settings.collisionLayerMask = std::uint64_t{ 1u } << 0u;
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto filtered = query.Evaluate(Candidate(grass));
        Require(filtered.status == GrassSceneQueryStatus::accepted,
            "collision layer mask must filter excluded layers");

        fixture = Fixture{};
        fixture.mismatchAvailability = true;
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto mismatch = query.Evaluate(Candidate(grass));
        Require(mismatch.status == GrassSceneQueryStatus::unsupported,
            "mismatched scene identity must fail closed");

        Fixture noBase;
        AddHit(noBase.ordinaryRay, Hit(1u, 1u, 0.1F, 5.0F),
            NgioBodyMetadata{ 1u, 0u, Key("Ref.esp", 1u), {} });
        auto noBaseSettings = RaySettings();
        query = NgioCollisionSceneQuery(noBase.owner, noBase.active, &noBase,
            noBaseSettings);
        const auto retainedWithoutBase = query.Evaluate(Candidate(grass));
        Require(retainedWithoutBase.status == GrassSceneQueryStatus::rejected,
            "ordinary collision without base-dependent settings must reject normally");
    }

    void TestVisualRulesAndDimensions()
    {
        Fixture fixture;
        const auto grass = Key("Grass.esp", 4u);
        const auto base = Key("Base.esp", 10u);
        const std::array<std::string_view, 1> ignoredNames{ "shape" };
        const std::array<NgioVisualShapeRule, 1> rules{
            NgioVisualShapeRule{ base, ignoredNames, {}, {}, false } };
        auto settings = RaySettings();
        settings.visualRules = rules;
        settings.rayCastMode = NgioRayCastMode::capsule;
        AddHit(fixture.ordinaryPhantom, Hit(1u, 1u, 0.2F, 2.0F), Body(1u, base));
        AddHit(fixture.ordinaryPhantom, Hit(2u, 2u, 0.1F, 9.0F),
            Body(2u, Key("Other.esp", 11u)));
        auto candidate = Candidate(grass);
        candidate.objectBounds = GrassObjectBounds{ { -50, -100, 0 }, { 50, 100, 1 } };
        NgioCollisionSceneQuery query(fixture.owner, fixture.active, &fixture, settings);
        const auto ignored = query.Evaluate(candidate);
        Require(ignored.status == GrassSceneQueryStatus::accepted,
            "ordinary visual ignore rule must remove an exact nearest shape");
        Require(!fixture.castRequests.empty() &&
                    fixture.castRequests.back().shape == NgioCastShape::capsule &&
                    std::fabs(fixture.castRequests.back().capsuleRadius - 50.0F) <
                        0.00001F,
            "capsule dimensions did not use object bounds deterministically");

        Fixture rayVisual;
        auto rayVisualSettings = settings;
        rayVisualSettings.rayCastMode = NgioRayCastMode::legacyRay;
        AddHit(rayVisual.ordinaryRay, Hit(1u, 1u, 0.1F, 9.0F), Body(1u, base));
        AddHit(rayVisual.ordinaryRay, Hit(2u, 2u, 0.2F, 20.0F),
            Body(2u, Key("Other.esp", 11u)));
        query = NgioCollisionSceneQuery(rayVisual.owner, rayVisual.active,
            &rayVisual, rayVisualSettings);
        const auto rayVisualException = query.Evaluate(candidate);
        Require(rayVisualException.status == GrassSceneQueryStatus::unsupported &&
                    rayVisual.visualCalls.size() == 1u &&
                    rayVisual.visualCalls[0].first == 1u &&
                    rayVisual.visualCalls[0].second[2] == 20.0F,
            "legacy ray visual exception must fail closed on source-undefined hitCliff");
        rayVisual.visualName = "different";
        rayVisual.visualCalls.clear();
        rayVisual.ordinaryRayCalls = 0u;
        query = NgioCollisionSceneQuery(rayVisual.owner, rayVisual.active,
            &rayVisual, rayVisualSettings);
        const auto rayVisualNonmatch = query.Evaluate(candidate);
        Require(rayVisualNonmatch.status == GrassSceneQueryStatus::rejected,
            "legacy ray visual nonmatch must retain the collision");

        fixture = Fixture{};
        fixture.visualBaseName = "BaseNode";
        fixture.visualName = "BaseNode:shape";
        AddHit(fixture.ordinaryPhantom, Hit(1u, 1u, 0.2F, 2.0F), Body(1u, base));
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto qualified = query.Evaluate(candidate);
        Require(qualified.status == GrassSceneQueryStatus::accepted,
            "visual rules must match baseObjectName:configuredName");

        fixture = Fixture{};
        fixture.visualPresent = false;
        AddHit(fixture.ordinaryPhantom, Hit(1u, 1u, 0.2F, 2.0F), Body(1u, base));
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto absentShape = query.Evaluate(candidate);
        Require(absentShape.status == GrassSceneQueryStatus::rejected,
            "ready visual result with no nearest shape must remain a collision");

        fixture.visualStatus = NgioProviderStatus::unsupported;
        const auto missingClassification = query.Evaluate(candidate);
        Require(missingClassification.status == GrassSceneQueryStatus::unsupported,
            "configured visual rules require exact provider classification");

        fixture = Fixture{};
        settings.visualRules = {};
        settings.rayCastMode = NgioRayCastMode::box;
        settings.widthOverride = 40.0F;
        AddHit(fixture.ordinaryPhantom, Hit(1u, 1u, 0.2F, 2.0F), Body(1u, base));
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto boxed = query.Evaluate(candidate);
        Require(boxed.status == GrassSceneQueryStatus::rejected &&
                    fixture.castRequests.back().shape == NgioCastShape::box &&
                    fixture.castRequests.back().halfExtents[0] == 20.0F &&
                    fixture.castRequests.back().halfExtents[1] == 20.0F &&
                    fixture.castRequests.back().halfExtents[2] == 20.0F &&
                    fixture.castRequests.back().verticalSpan == 40.0F,
            "explicit width must define box half extents");

        fixture = Fixture{};
        settings.visualRules = {};
        settings.widthOverride.reset();
        settings.rayCastMode = NgioRayCastMode::capsule;
        candidate.objectBounds = GrassObjectBounds{ { 0, 1, 0 }, { 100, 101, 1 } };
        AddHit(fixture.ordinaryPhantom, Hit(1u, 1u, 0.2F, 2.0F), Body(1u, base));
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto sourceFallback = query.Evaluate(candidate);
        Require(sourceFallback.status == GrassSceneQueryStatus::rejected &&
                    std::fabs(fixture.castRequests.back().capsuleRadius - 20.0F) <
                        0.00001F,
            "source X-endpoint fallback must retain default radius 20 before multiplier");

        fixture = Fixture{};
        candidate.objectBounds = GrassObjectBounds{ { 1, 0, 0 }, { 101, 100, 1 } };
        AddHit(fixture.ordinaryPhantom, Hit(1u, 1u, 0.2F, 2.0F), Body(1u, base));
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto useful = query.Evaluate(candidate);
        Require(useful.status == GrassSceneQueryStatus::rejected &&
                    std::fabs(fixture.castRequests.back().capsuleRadius - 25.0F) <
                        0.00001F,
            "useful bounds must apply max(widthX,widthY)*0.5 only after source branch");

        fixture = Fixture{};
        candidate.objectBounds = GrassObjectBounds{ { 1, 0, 0 }, { 102, 100, 1 } };
        AddHit(fixture.ordinaryPhantom, Hit(1u, 1u, 0.2F, 2.0F), Body(1u, base));
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto oddPhantomSpan = query.Evaluate(candidate);
        Require(oddPhantomSpan.status == GrassSceneQueryStatus::rejected &&
                    std::fabs(fixture.castRequests.back().halfExtents[0] - 25.25F) <
                        0.00001F,
            "phantom dimensions must retain floating half-span semantics for odd spans");

        fixture = Fixture{};
        candidate.objectBounds = GrassObjectBounds{ { 1, 10, 0 }, { 101, 10, 1 } };
        AddHit(fixture.ordinaryPhantom, Hit(1u, 1u, 0.2F, 2.0F), Body(1u, base));
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto zeroYSpan = query.Evaluate(candidate);
        Require(zeroYSpan.status == GrassSceneQueryStatus::unsupported,
            "source-selected zero Y span must fail closed rather than use fallback");
    }

    void TestPairOnlyFirstBodyVisualRouting()
    {
        Fixture fixture;
        const auto grass = Key("Grass.esp", 4u);
        const auto firstBase = Key("First.esp", 30u);
        const auto secondBase = Key("Second.esp", 31u);
        const std::array<std::string_view, 1> ignoredNames{ "shape" };
        const std::array<NgioVisualShapeRule, 1> rules{
            NgioVisualShapeRule{ firstBase, ignoredNames, {}, {}, false } };
        auto settings = RaySettings();
        settings.rayCastMode = NgioRayCastMode::capsule;
        settings.visualRules = rules;
        // Both bodies are accepted pair-only results. The first accepted
        // body is the project-defined stable order used for ordinary visual
        // routing; no unavailable phantom contact geometry is consulted.
        AddHit(fixture.ordinaryPhantom,
            Hit(1u, 10u, 0.0F, 100.0F), Body(1u, firstBase));
        AddHit(fixture.ordinaryPhantom,
            Hit(2u, 11u, 0.0F, -100.0F), Body(2u, secondBase));
        NgioCollisionSceneQuery query(fixture.owner, fixture.active,
            &fixture, settings);
        const auto first = query.Evaluate(Candidate(grass));
        Require(first.status == GrassSceneQueryStatus::accepted &&
                    fixture.visualCalls.size() == 1u &&
                    fixture.visualCalls[0].first == 1u,
            "pair-only visual routing selects the first accepted body");
        fixture.visualCalls.clear();
        const auto repeated = query.Evaluate(Candidate(grass));
        Require(repeated.status == GrassSceneQueryStatus::accepted &&
                    fixture.visualCalls.size() == 1u &&
                    fixture.visualCalls[0].first == 1u,
            "repeated pair-only routing preserves project first-body order");
    }

    std::unique_ptr<NgioCollisionSceneQuery> BuildOwnedSettingsQuery(
        Fixture& fixture,
        const FormKey& base)
    {
        auto settings = RaySettings();
        settings.rayCastMode = NgioRayCastMode::capsule;
        std::vector<FormKey> ignored{ Key("NotIgnored.esp", 99u) };
        std::vector<std::string_view> names{ "shape" };
        std::vector<NgioVisualShapeRule> rules{
            NgioVisualShapeRule{ base, names, {}, {}, false } };
        settings.ignoredBases = ignored;
        settings.visualRules = rules;
        AddHit(fixture.ordinaryPhantom, Hit(1u, 1u, 0.2F, 2.0F), Body(1u, base));
        return std::make_unique<NgioCollisionSceneQuery>(
            fixture.owner, fixture.active, &fixture, settings);
    }

    void TestOwnedSettingsAndBoundedIndexes()
    {
        Fixture fixture;
        const auto grass = Key("Grass.esp", 4u);
        const auto base = Key("Base.esp", 10u);
        auto ownedQuery = BuildOwnedSettingsQuery(fixture, base);
        const auto afterSourceLifetime = ownedQuery->Evaluate(Candidate(grass));
        Require(afterSourceLifetime.status == GrassSceneQueryStatus::accepted,
            "scene query must own copied settings strings and collections");

        auto unresolved = NgioCollisionSettings::WithNormalizedProviderPolicies();
        unresolved.rayCastEnabled = true;
        unresolved.rayCastMode = NgioRayCastMode::legacyRay;
        unresolved.rayDepth = 1.0F;
        unresolved.rayHeight = 1.0F;
        auto query = NgioCollisionSceneQuery(fixture.owner, fixture.active,
            &fixture, unresolved);
        Require(query.Evaluate(Candidate(grass)).status ==
                    GrassSceneQueryStatus::unsupported,
            "enabled settings without explicit width/mask resolution must fail closed");

        auto capped = RaySettings();
        capped.maximumHits = 65537u;
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, capped);
        Require(query.Evaluate(Candidate(grass)).status ==
                    GrassSceneQueryStatus::unsupported,
            "provider hit cap above bounded workload must fail closed");
        capped = RaySettings();
        capped.maximumBodies = 65537u;
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, capped);
        Require(query.Evaluate(Candidate(grass)).status ==
                    GrassSceneQueryStatus::unsupported,
            "provider body cap above bounded workload must fail closed");

        Fixture unsorted;
        AddHit(unsorted.ordinaryRay, Hit(2u, 1u, 0.1F, 2.0F), Body(2u, base));
        AddHit(unsorted.ordinaryRay, Hit(1u, 2u, 0.2F, 3.0F), Body(1u, base));
        std::swap(unsorted.ordinaryRay.bodies[0], unsorted.ordinaryRay.bodies[1]);
        query = NgioCollisionSceneQuery(unsorted.owner, unsorted.active,
            &unsorted, RaySettings());
        Require(query.Evaluate(Candidate(grass)).status ==
                    GrassSceneQueryStatus::unsupported,
            "provider body identities must be strictly sorted for bounded lookup");
    }

    void TestCliffRelocationAndForceFit()
    {
        Fixture fixture;
        const auto grass = Key("Grass.esp", 4u);
        const auto cliff = Key("Cliff.esp", 20u);
        std::array<FormKey, 1> cliffs{ cliff };
        auto settings = RaySettings();
        settings.cliffsEnabled = true;
        settings.cliffBases = cliffs;
        AddHit(fixture.ordinaryRay, Hit(1u, 1u, 0.5F, 2.0F), Body(1u, cliff));
        AddHit(fixture.upward, Hit(1u, 1u, 0.2F, 100.0F,
            { 0.0F, 0.0F, -1.0F }),
            Body(1u, cliff));
        for (auto& support : fixture.supports) {
            AddHit(support, Hit(1u, 1u, 0.4F, 100.0F), Body(1u, cliff));
        }
        auto candidate = Candidate(grass);
        NgioCollisionSceneQuery query(fixture.owner, fixture.active, &fixture, settings);
        const auto relocated = query.Evaluate(candidate);
        Require(relocated.status == GrassSceneQueryStatus::relocated,
            "supported cliff must relocate");
        Require(relocated.relocatedHeight == 100.0F && relocated.forceFitToSlope,
            "cliff relocation height and fit flag are not preserved");
        Require(relocated.relocatedNormal == std::array<float, 3>{ 0.0F, 0.0F, 1.0F },
            "cliff normal must be negated");
        Require(fixture.supports[0].hits.size() == 1u && fixture.rayCalls == 6u,
            "cliff relocation must issue upward and four support rays");
        Require(fixture.castRequests.size() == 6u &&
                    fixture.castRequests[2].start[0] == 90.0F &&
                    fixture.castRequests[2].start[1] == 20.0F &&
                    fixture.castRequests[3].start[0] == -70.0F &&
                    fixture.castRequests[4].start[1] == 100.0F &&
                    fixture.castRequests[5].start[1] == -60.0F,
            "support offsets must use one 80-unit fallback width");

        fixture = Fixture{};
        candidate.objectBounds = GrassObjectBounds{ { -10, -20, 0 }, { 91, 80, 1 } };
        AddHit(fixture.ordinaryRay, Hit(1u, 1u, 0.5F, 2.0F), Body(1u, cliff));
        AddHit(fixture.upward, Hit(1u, 1u, 0.2F, 100.0F,
            { 0.0F, 0.0F, -1.0F }), Body(1u, cliff));
        for (auto& support : fixture.supports) {
            AddHit(support, Hit(1u, 1u, 0.4F, 100.0F), Body(1u, cliff));
        }
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto usefulBounds = query.Evaluate(candidate);
        Require(usefulBounds.status == GrassSceneQueryStatus::relocated &&
                    fixture.castRequests[2].start[0] == 100.0F &&
                    fixture.castRequests[3].start[0] == -80.0F &&
                    fixture.castRequests[4].start[1] == 110.0F &&
                    fixture.castRequests[5].start[1] == -70.0F,
            "support offsets must use max(abs(span)/2)+40 in game units");
        candidate.objectBounds.reset();

        fixture = Fixture{};
        settings.cliffBases = cliffs;
        AddHit(fixture.ordinaryRay, Hit(1u, 1u, 0.5F, 2.0F), Body(1u, cliff));
        fixture.upward.status = NgioProviderStatus::noHit;
        fixture.falseCliff.status = NgioProviderStatus::noHit;
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto falseCliff = query.Evaluate(candidate);
        Require(falseCliff.status == GrassSceneQueryStatus::accepted &&
                    !falseCliff.forceFitToSlope,
            "unchanged non-selected cliff must false-cliff accept");

        fixture = Fixture{};
        candidate.waterState = 2u;
        AddHit(fixture.ordinaryRay, Hit(1u, 1u, 0.5F, 2.0F), Body(1u, cliff));
        fixture.falseCliff.status = NgioProviderStatus::noHit;
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto belowWater = query.Evaluate(candidate);
        Require(belowWater.status == GrassSceneQueryStatus::accepted,
            "resolved below-only water mode must skip cliff relocation");
        Require(fixture.rayCalls == 2u,
            "below-only cliff skip must avoid upward and support rays");

        Fixture phantomVisualCliff;
        const auto ordinaryShapeBase = Key("Ordinary.esp", 22u);
        const std::array<std::string_view, 1> ordinaryIgnored{ "shape" };
        const std::array<NgioVisualShapeRule, 1> phantomRules{
            NgioVisualShapeRule{ cliff, ordinaryIgnored, {}, {}, false } };
        auto phantomSettings = settings;
        phantomSettings.rayCastMode = NgioRayCastMode::capsule;
        phantomSettings.visualRules = phantomRules;
        AddHit(phantomVisualCliff.ordinaryPhantom,
            Hit(1u, 1u, 0.2F, 2.0F), Body(1u, cliff));
        AddHit(phantomVisualCliff.ordinaryPhantom,
            Hit(2u, 2u, 0.3F, 3.0F), Body(2u, ordinaryShapeBase));
        AddHit(phantomVisualCliff.upward,
            Hit(1u, 1u, 0.2F, 100.0F, { 0.0F, 0.0F, -1.0F }), Body(1u, cliff));
        for (auto& support : phantomVisualCliff.supports) {
            AddHit(support, Hit(1u, 1u, 0.4F, 100.0F), Body(1u, cliff));
        }
        candidate.waterState = 0u;
        candidate.objectBounds.reset();
        query = NgioCollisionSceneQuery(phantomVisualCliff.owner,
            phantomVisualCliff.active, &phantomVisualCliff, phantomSettings);
        const auto phantomCliffPriority = query.Evaluate(candidate);
        Require(phantomCliffPriority.status == GrassSceneQueryStatus::relocated,
            "phantom visual match must not bypass retained cliff relocation");

        Fixture absentCliffVisual;
        const std::array<std::string_view, 1> allowedShape{ "shape" };
        const std::array<NgioVisualShapeRule, 1> absentRules{
            NgioVisualShapeRule{ cliff, {}, allowedShape, allowedShape, false } };
        auto absentSettings = settings;
        absentSettings.visualRules = absentRules;
        absentCliffVisual.visualPresent = false;
        AddHit(absentCliffVisual.ordinaryRay,
            Hit(1u, 1u, 0.5F, 2.0F), Body(1u, cliff));
        AddHit(absentCliffVisual.upward,
            Hit(1u, 1u, 0.2F, 100.0F, { 0.0F, 0.0F, -1.0F }), Body(1u, cliff));
        for (auto& support : absentCliffVisual.supports) {
            AddHit(support, Hit(1u, 1u, 0.4F, 100.0F), Body(1u, cliff));
        }
        query = NgioCollisionSceneQuery(absentCliffVisual.owner,
            absentCliffVisual.active, &absentCliffVisual, absentSettings);
        const auto absentCliffObject = query.Evaluate(candidate);
        Require(absentCliffObject.status == GrassSceneQueryStatus::relocated,
            "ready absent nearest cliff object must pass visual checks");
    }

    void TestCliffSelectionAndSupportFailures()
    {
        const auto grass = Key("Grass.esp", 4u);
        const auto cliff = Key("Cliff.esp", 20u);
        const auto other = Key("Other.esp", 21u);
        std::array<FormKey, 1> cliffs{ cliff };
        auto settings = RaySettings();
        settings.cliffsEnabled = true;
        settings.cliffBases = cliffs;

        Fixture nonCliffSelected;
        AddHit(nonCliffSelected.ordinaryRay,
            Hit(1u, 1u, 0.5F, 2.0F), Body(1u, cliff));
        AddHit(nonCliffSelected.upward,
            Hit(2u, 1u, 0.1F, 120.0F), Body(2u, other));
        AddHit(nonCliffSelected.upward,
            Hit(1u, 2u, 0.2F, 100.0F), Body(1u, cliff));
        nonCliffSelected.falseCliff.status = NgioProviderStatus::noHit;
        NgioCollisionSceneQuery query(nonCliffSelected.owner,
            nonCliffSelected.active, &nonCliffSelected, settings);
        const auto selected = query.Evaluate(Candidate(grass));
        Require(selected.status == GrassSceneQueryStatus::accepted,
            "minimum-fraction non-cliff must block cliff relocation");

        Fixture higherSlopeFailure;
        AddHit(higherSlopeFailure.ordinaryRay,
            Hit(1u, 1u, 0.5F, 2.0F), Body(1u, cliff));
        AddHit(higherSlopeFailure.upward,
            Hit(1u, 1u, 0.1F, 100.0F, { 0.0F, 0.0F, -1.0F }),
            Body(1u, cliff));
        AddHit(higherSlopeFailure.upward,
            Hit(1u, 2u, 0.2F, 200.0F, { 0.0F, 0.0F, 1.0F }),
            Body(1u, cliff));
        higherSlopeFailure.falseCliff.status = NgioProviderStatus::noHit;
        query = NgioCollisionSceneQuery(higherSlopeFailure.owner,
            higherSlopeFailure.active, &higherSlopeFailure, settings);
        const auto immediateFailure = query.Evaluate(Candidate(grass));
        Require(immediateFailure.status == GrassSceneQueryStatus::accepted &&
                    higherSlopeFailure.rayCalls == 3u,
            "a newly higher cliff with rejected slope must stop immediately");

        Fixture invalidNormal;
        AddHit(invalidNormal.ordinaryRay,
            Hit(1u, 1u, 0.5F, 2.0F), Body(1u, cliff));
        AddHit(invalidNormal.upward,
            Hit(1u, 1u, 0.1F, 100.0F, { 0.0F, 0.0F, -0.5F }),
            Body(1u, cliff));
        query = NgioCollisionSceneQuery(invalidNormal.owner,
            invalidNormal.active, &invalidNormal, settings);
        const auto invalid = query.Evaluate(Candidate(grass));
        Require(invalid.status == GrassSceneQueryStatus::unsupported,
            "non-unit cliff normals must fail closed");

        const std::array<std::string_view, 1> allowedNames{ "shape" };
        const std::array<NgioVisualShapeRule, 1> cliffRules{
            NgioVisualShapeRule{ cliff, {}, allowedNames, {}, false } };
        auto visualSettings = settings;
        visualSettings.visualRules = cliffRules;
        Fixture visual;
        AddHit(visual.ordinaryRay,
            Hit(1u, 1u, 0.5F, 2.0F), Body(1u, cliff));
        AddHit(visual.upward,
            Hit(1u, 1u, 0.1F, 100.0F, { 0.0F, 0.0F, -1.0F }),
            Body(1u, cliff));
        AddHit(visual.upward,
            Hit(2u, 2u, 0.2F, 120.0F, { 0.0F, 0.0F, -1.0F }),
            Body(2u, cliff));
        for (auto& support : visual.supports) {
            AddHit(support, Hit(1u, 1u, 0.2F, 120.0F), Body(1u, cliff));
        }
        query = NgioCollisionSceneQuery(visual.owner, visual.active, &visual,
            visualSettings);
        const auto visualRelocation = query.Evaluate(Candidate(grass));
        Require(visualRelocation.status == GrassSceneQueryStatus::relocated &&
                    visual.visualCalls.size() == 1u &&
                    visual.visualCalls[0].first == 1u &&
                    visual.visualCalls[0].second[2] == 120.0F,
            "cliff visual rule must use selected body at independent best position");

        Fixture tie;
        AddHit(tie.ordinaryRay, Hit(1u, 1u, 0.5F, 2.0F), Body(1u, cliff));
        AddHit(tie.upward, Hit(1u, 1u, 0.1F, 100.0F,
            { 0.70710677F, 0.0F, -0.70710677F }), Body(1u, cliff));
        AddHit(tie.upward, Hit(2u, 2u, 0.2F, 100.0F,
            { 0.0F, 0.70710677F, -0.70710677F }), Body(2u, cliff));
        for (auto& support : tie.supports) {
            AddHit(support, Hit(1u, 1u, 0.2F, 100.0F), Body(1u, cliff));
        }
        query = NgioCollisionSceneQuery(tie.owner, tie.active, &tie, settings);
        const auto tied = query.Evaluate(Candidate(grass));
        Require(tied.status == GrassSceneQueryStatus::relocated &&
                    tied.relocatedNormal[0] < 0.0F &&
                    tied.relocatedNormal[1] == 0.0F,
            "strict higher-Z ties must preserve the first provider hit");

        Fixture missingSupport;
        AddHit(missingSupport.ordinaryRay,
            Hit(1u, 1u, 0.5F, 2.0F), Body(1u, cliff));
        AddHit(missingSupport.upward,
            Hit(1u, 1u, 0.1F, 100.0F,
                { 0.0F, 0.0F, -1.0F }), Body(1u, cliff));
        for (auto& support : missingSupport.supports) {
            AddHit(support, Hit(1u, 1u, 0.2F, 100.0F),
                NgioBodyMetadata{ 1u, 0u, Key("Ref.esp", 1u), {} });
        }
        missingSupport.falseCliff.status = NgioProviderStatus::noHit;
        query = NgioCollisionSceneQuery(missingSupport.owner,
            missingSupport.active, &missingSupport, settings);
        const auto supportFailure = query.Evaluate(Candidate(grass));
        Require(supportFailure.status == GrassSceneQueryStatus::accepted &&
                    supportFailure.forceFitToSlope,
            "missing support base must fail support while retaining fit state");

        Fixture legacyFalseCliff;
        const auto falseBase = Key("False.esp", 23u);
        const std::array<std::string_view, 1> ignoredShape{ "shape" };
        const std::array<NgioVisualShapeRule, 1> falseRules{
            NgioVisualShapeRule{ falseBase, ignoredShape, {}, {}, false } };
        auto legacySettings = settings;
        legacySettings.visualRules = falseRules;
        AddHit(legacyFalseCliff.ordinaryRay,
            Hit(1u, 1u, 0.2F, 2.0F), Body(1u, cliff));
        legacyFalseCliff.upward.status = NgioProviderStatus::noHit;
        AddHit(legacyFalseCliff.falseCliff,
            Hit(2u, 2u, 0.2F, 2.0F), Body(2u, falseBase));
        query = NgioCollisionSceneQuery(legacyFalseCliff.owner,
            legacyFalseCliff.active, &legacyFalseCliff, legacySettings);
        const auto undefinedFalseCliff = query.Evaluate(Candidate(grass));
        Require(undefinedFalseCliff.status == GrassSceneQueryStatus::unsupported,
            "legacy false-cliff visual match must preserve source-undefined control flow");

        Fixture missingFalseBase;
        AddHit(missingFalseBase.ordinaryRay,
            Hit(1u, 1u, 0.2F, 2.0F), Body(1u, cliff));
        missingFalseBase.upward.status = NgioProviderStatus::noHit;
        AddHit(missingFalseBase.falseCliff,
            Hit(2u, 2u, 0.2F, 2.0F),
            NgioBodyMetadata{ 2u, 0u, Key("Ref.esp", 2u), {} });
        query = NgioCollisionSceneQuery(missingFalseBase.owner,
            missingFalseBase.active, &missingFalseBase, settings);
        const auto missingFalseBaseResult = query.Evaluate(Candidate(grass));
        Require(missingFalseBaseResult.status == GrassSceneQueryStatus::rejected,
            "false-cliff retained missing-base non-cliff must reject, not become unsupported");
    }

    void TestProviderFailuresAndNonfinite()
    {
        Fixture fixture;
        const auto grass = Key("Grass.esp", 4u);
        auto settings = RaySettings();
        fixture.ordinaryRay.status = NgioProviderStatus::unsupported;
        NgioCollisionSceneQuery query(fixture.owner, fixture.active, &fixture, settings);
        const auto unsupported = query.Evaluate(Candidate(grass));
        Require(unsupported.status == GrassSceneQueryStatus::unsupported,
            "provider unsupported status must propagate fail-closed");

        fixture = Fixture{};
        AddHit(fixture.ordinaryRay, Hit(1u, 1u,
            std::numeric_limits<float>::quiet_NaN(), 1.0F),
            Body(1u, Key("Base.esp", 10u)));
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active, &fixture, settings);
        const auto nonfinite = query.Evaluate(Candidate(grass));
        Require(nonfinite.status == GrassSceneQueryStatus::unsupported,
            "nonfinite provider hit must fail closed");

        fixture = Fixture{};
        auto pairOnlyGeometry = Hit(1u, 1u,
            std::numeric_limits<float>::quiet_NaN(),
            std::numeric_limits<float>::quiet_NaN(),
            { std::numeric_limits<float>::quiet_NaN(),
                std::numeric_limits<float>::quiet_NaN(),
                std::numeric_limits<float>::quiet_NaN() });
        AddHit(fixture.ordinaryPhantom, pairOnlyGeometry,
            Body(1u, Key("Base.esp", 10u)));
        auto capsuleSettings = settings;
        capsuleSettings.rayCastMode = NgioRayCastMode::capsule;
        query = NgioCollisionSceneQuery(fixture.owner, fixture.active,
            &fixture, capsuleSettings);
        const auto pairOnly = query.Evaluate(Candidate(grass));
        Require(pairOnly.status == GrassSceneQueryStatus::rejected,
            "pair-only phantom hit must not consume unavailable geometry");
    }

    void TestProviderOwnedIdentityPointers()
    {
        Fixture fixture;
        const auto ownerCopy = fixture.owner;
        const auto owned = fixture.CheckScene(ownerCopy);
        Require(owned.reportedIdentity == &fixture.owner,
            "fixture reports its owned owner identity, not the argument address");

        const auto unknown = fixture.CheckScene(Identity(777));
        Require(unknown.reportedIdentity == nullptr,
            "fixture does not return a dangling identity for an unknown copy");

        fixture.mismatchAvailability = true;
        const auto mismatch = fixture.CheckScene(fixture.owner);
        Require(mismatch.reportedIdentity == &fixture.mismatchIdentity,
            "fixture mismatch uses an owned identity");
    }
}

int main()
{
    try {
        TestValidationAndIgnoredGrass();
        TestBoundSettingsReachSceneQuery();
        TestTextureOrderAndSceneRoles();
        TestReductionAndFiltering();
        TestVisualRulesAndDimensions();
        TestPairOnlyFirstBodyVisualRouting();
        TestOwnedSettingsAndBoundedIndexes();
        TestCliffRelocationAndForceFit();
        TestCliffSelectionAndSupportFailures();
        TestProviderFailuresAndNonfinite();
        TestProviderOwnedIdentityPointers();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
