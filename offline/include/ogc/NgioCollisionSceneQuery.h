#pragma once

#include "ogc/GrassSceneQuery.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace ogc
{
    // This interface deliberately describes provider facts, not Havok/NIF
    // objects.  A native adapter may be added later, but it must first map its
    // results into these bounded, deterministic records.
    enum class NgioProviderStatus : std::uint8_t
    {
        ready,
        noHit,
        unsupported,
        queryError,
        invalidInput,
    };

    struct NgioSceneAvailabilityResult
    {
        NgioProviderStatus status{ NgioProviderStatus::invalidInput };
        // Borrowed identity; null means that the provider does not know the
        // requested scene. It is provider-owned and remains valid only until
        // the next provider operation; Build/rebuild/destruction also
        // invalidate all borrowed results.
        const GrassSceneCellIdentity* reportedIdentity{};
        std::string error;
    };

    enum class NgioHitGeometryKind : std::uint8_t
    {
        rayContact,
        phantomBodyPair,
    };

    struct NgioRawHit
    {
        // Zero is reserved for a missing body identity.  The provider must
        // supply a stable nonzero identity and a strictly increasing order.
        std::uint64_t bodyId{};
        std::uint64_t collectorOrder{};
        float fraction{};
        std::array<float, 3> position{};
        std::array<float, 3> normal{};
        // Ray hits carry contact geometry. Phantom hits carry only the
        // source-observed body/collector pair; their geometry is unavailable.
        NgioHitGeometryKind geometryKind{ NgioHitGeometryKind::rayContact };
    };

    struct NgioBodyMetadata
    {
        std::uint64_t bodyId{};
        std::uint8_t collisionLayer{};
        std::optional<FormKey> reference;
        std::optional<FormKey> base;
    };

    struct NgioHitBatchResult
    {
        // The reported identity pointer and hits/bodies are borrowed
        // provider-owned results. The normalized provider contract keeps them
        // valid until the next provider operation; Build/rebuild/destruction
        // also invalidate them. Callers must consume them before another
        // operation. Providers are not required to be reentrant or
        // thread-safe unless they state a stronger contract.
        NgioProviderStatus status{ NgioProviderStatus::invalidInput };
        const GrassSceneCellIdentity* reportedIdentity{};
        std::span<const NgioRawHit> hits;
        std::span<const NgioBodyMetadata> bodies;
        std::string error;
        // Populated only by the normalized capsule provider after its
        // bounded BVH broad phase. This is a diagnostic work count, not a
        // native/Havok performance claim; null means that no such metric is
        // available for this result.
        std::optional<std::size_t> narrowPhaseCandidateCount;
    };

    struct NgioTextureSampleResult
    {
        NgioProviderStatus status{ NgioProviderStatus::invalidInput };
        // Borrowed provider-owned identity; null means unknown/unavailable.
        // Build/rebuild/destruction invalidate it.
        const GrassSceneCellIdentity* reportedIdentity{};
        std::optional<FormKey> texture;
        std::string error;
    };

    struct NgioVisualShapeResult
    {
        NgioProviderStatus status{ NgioProviderStatus::invalidInput };
        // The source compares both an exact child name and
        // baseObjectName:childName.  A ready result with no nearest shape is
        // legitimate and means that neither comparison can match.
        std::string_view baseObjectName;
        std::string_view nearestShapeName;
        bool nearestShapePresent{};
        std::string error;
    };

    enum class NgioCastShape : std::uint8_t
    {
        ray,
        capsule,
        box,
    };

    struct NgioCastRequest
    {
        NgioCastShape shape{ NgioCastShape::ray };
        std::array<float, 3> start{};
        std::array<float, 3> end{};
        std::array<float, 3> halfExtents{};
        float capsuleRadius{};
        // Full local vertical span; halfExtents[2] is its explicit half
        // extent for phantom requests. Rays still expose their endpoints.
        float verticalSpan{};
    };

    class NgioCollisionSceneProvider
    {
    public:
        virtual ~NgioCollisionSceneProvider() = default;

        [[nodiscard]] virtual NgioSceneAvailabilityResult CheckScene(
            const GrassSceneCellIdentity& identity) const = 0;

        [[nodiscard]] virtual NgioTextureSampleResult SampleLandscapeTexture(
            const GrassSceneCellIdentity& owner,
            const std::array<float, 3>& position) const = 0;

        [[nodiscard]] virtual NgioHitBatchResult QueryRay(
            const GrassSceneCellIdentity& active,
            const NgioCastRequest& request) const = 0;

        [[nodiscard]] virtual NgioHitBatchResult QueryPhantom(
            const GrassSceneCellIdentity& owner,
            const NgioCastRequest& request) const = 0;

        [[nodiscard]] virtual NgioVisualShapeResult ClassifyNearestVisualShape(
            const GrassSceneCellIdentity& active,
            std::uint64_t bodyId,
            const std::array<float, 3>& point) const = 0;
    };

    enum class NgioRayCastMode : std::uint8_t
    {
        legacyRay = 0,
        capsule = 1,
        box = 2,
        unknown = 0xff,
    };

    enum class NgioCliffWaterPolicy : std::uint8_t
    {
        unknown,
        projectBelowOnlyModes,
    };

    enum class NgioEndpointPolicy : std::uint8_t
    {
        unknown,
        inclusiveNormalized,
    };

    enum class NgioBackfacePolicy : std::uint8_t
    {
        unknown,
        providerResolved,
    };

    struct NgioVisualShapeRule
    {
        FormKey base;
        std::span<const std::string_view> ordinaryIgnoredNames;
        std::span<const std::string_view> cliffAllowedNames;
        std::span<const std::string_view> cliffBlockedNames;
        bool steep{};
    };

    struct NgioCollisionSettings
    {
        bool rayCastEnabled{};
        bool cliffsEnabled{};
        NgioRayCastMode rayCastMode{ NgioRayCastMode::unknown };
        float rayDepth{};
        float rayHeight{};
        float textureWidth{};
        NgioEndpointPolicy endpointPolicy{ NgioEndpointPolicy::unknown };
        NgioBackfacePolicy backfacePolicy{ NgioBackfacePolicy::unknown };
        std::optional<float> widthOverride;
        // These values are intentionally unresolved unless a caller supplies
        // them.  The adapter does not claim that a copied INI/default value
        // is the effective NGIO setting.
        std::optional<float> widthMultiplier;
        std::optional<std::uint64_t> collisionLayerMask;
        std::span<const FormKey> ignoredGrass;
        std::span<const FormKey> ignoredBases;
        std::span<const FormKey> ignoredTextures;
        std::span<const FormKey> cliffBases;
        std::span<const NgioVisualShapeRule> visualRules;
        NgioCliffWaterPolicy cliffWaterPolicy{ NgioCliffWaterPolicy::unknown };
        std::size_t maximumHits{ 4096u };
        std::size_t maximumBodies{ 4096u };

        // The two numeric values are confirmed by GrassRuntimeHeightMode.
        // Callers must opt into this mapping; the default is deliberately
        // unknown so a future enum change cannot silently relocate cliffs.
        [[nodiscard]] static NgioCollisionSettings
            WithProjectWaterModes() noexcept;

        // Explicitly acknowledges the normalized provider boundary. It does
        // not resolve the effective ray-cast mode, which remains unknown.
        [[nodiscard]] static NgioCollisionSettings
            WithNormalizedProviderPolicies() noexcept;
    };

    class NgioCollisionSceneQuery final : public GrassSceneQuery
    {
    public:
        NgioCollisionSceneQuery(
            GrassSceneCellIdentity owner,
            GrassSceneCellIdentity active,
            const NgioCollisionSceneProvider* provider,
            NgioCollisionSettings settings) noexcept;

        [[nodiscard]] const GrassSceneCellIdentity& CellIdentity()
            const noexcept override;

        [[nodiscard]] GrassSceneQueryResult Evaluate(
            const GrassSceneCandidate& candidate) const override;

    private:
        struct OwnedSettings;

        GrassSceneCellIdentity owner_;
        GrassSceneCellIdentity active_;
        const NgioCollisionSceneProvider* provider_{};
        std::shared_ptr<const OwnedSettings> settings_;
    };
}
