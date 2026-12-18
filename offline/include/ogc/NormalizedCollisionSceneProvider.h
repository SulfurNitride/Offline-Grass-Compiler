#pragma once

#include "ogc/CollisionBvh.h"
#include "ogc/NgioCollisionSceneQuery.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    // This provider is a deliberately project-normalized ray and static
    // capsule-phantom seam. It owns a complete, deterministic set of scene
    // records and does not decode native NIF/Havok/MOPP data or infer Skyrim
    // scene membership.
    enum class NormalizedCollisionProviderStatus : std::uint8_t
    {
        ready,
        invalidInput,
        invalidSceneIdentity,
        duplicateSceneIdentity,
        invalidBody,
        duplicateBodyIdentity,
        missingBodyMetadata,
        unusedBodyMetadata,
        invalidTriangle,
        bvhFailure,
        resourceLimit,
        allocationFailure,
        unsupportedRepresentation,
    };

    struct NormalizedCollisionProviderBuildResult
    {
        NormalizedCollisionProviderStatus status{
            NormalizedCollisionProviderStatus::invalidInput };
        std::size_t sceneIndex{};
        std::size_t recordIndex{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NormalizedCollisionProviderStatus::ready;
        }
    };

    struct NormalizedCollisionSceneDefinition
    {
        GrassSceneCellIdentity identity;
        std::span<const CollisionTriangle> triangles;
        std::span<const NgioBodyMetadata> bodies;
    };

    struct NormalizedCollisionProviderLimits
    {
        // These are conservative offline-provider bounds, not claims about
        // native scene or file-format limits.
        std::size_t maximumScenes{ 256u };
        std::size_t maximumTriangles{ 65536u };
        std::size_t maximumBodies{ 65536u };
        // A ready ray batch exposes the scene's already-owned sorted body
        // table. Keep that inherited batch bounded for NGIO consumers.
        std::size_t maximumReturnedBodies{ 4096u };
        std::size_t maximumInputBytes{ 64u * 1024u * 1024u };
        std::size_t maximumQueryHits{ 4096u };
        CollisionBvhLimits bvhLimits{ 65536u, 131072u, 4u };
    };

    class NormalizedCollisionSceneProvider final
        : public NgioCollisionSceneProvider
    {
    public:
        // Query methods use one mutable result workspace. This provider is
        // intentionally single-query-at-a-time and is not thread-safe or
        // reentrant; callers must consume returned spans before the next
        // provider operation.
        NormalizedCollisionSceneProvider() = default;
        ~NormalizedCollisionSceneProvider() override;

        NormalizedCollisionSceneProvider(
            const NormalizedCollisionSceneProvider&) = delete;
        NormalizedCollisionSceneProvider& operator=(
            const NormalizedCollisionSceneProvider&) = delete;
        NormalizedCollisionSceneProvider(
            NormalizedCollisionSceneProvider&&) = delete;
        NormalizedCollisionSceneProvider& operator=(
            NormalizedCollisionSceneProvider&&) = delete;

        // Build is all-or-nothing. Inputs may be temporary views: all scene,
        // body, and FormKey data are copied before a successful return. An
        // empty definition list is a successfully built provider with no
        // known scenes; a definition with no triangles is a known empty scene.
        [[nodiscard]] NormalizedCollisionProviderBuildResult Build(
            std::span<const NormalizedCollisionSceneDefinition> definitions,
            const NormalizedCollisionProviderLimits& limits = {});

        [[nodiscard]] bool Ready() const noexcept
        {
            return built_;
        }

        [[nodiscard]] std::size_t SceneCount() const noexcept
        {
            return scenes_.size();
        }

        [[nodiscard]] std::optional<std::size_t> SceneTriangleCount(
            const GrassSceneCellIdentity& identity) const noexcept;

        [[nodiscard]] std::optional<std::size_t> SceneBodyCount(
            const GrassSceneCellIdentity& identity) const noexcept;

        // This reports the configured bounded hit workspace limit from Build,
        // independent of allocator capacity. Query
        // result spans and reported identity pointers are borrowed provider-
        // owned values. They remain valid only until the next provider
        // operation; Build/rebuild/destruction also invalidate them.
        [[nodiscard]] std::size_t QueryHitWorkspaceCapacity() const noexcept;

        [[nodiscard]] NgioSceneAvailabilityResult CheckScene(
            const GrassSceneCellIdentity& identity) const override;

        [[nodiscard]] NgioTextureSampleResult SampleLandscapeTexture(
            const GrassSceneCellIdentity& owner,
            const std::array<float, 3>& position) const override;

        [[nodiscard]] NgioHitBatchResult QueryRay(
            const GrassSceneCellIdentity& active,
            const NgioCastRequest& request) const override;

        [[nodiscard]] NgioHitBatchResult QueryPhantom(
            const GrassSceneCellIdentity& owner,
            const NgioCastRequest& request) const override;

        [[nodiscard]] NgioVisualShapeResult ClassifyNearestVisualShape(
            const GrassSceneCellIdentity& active,
            std::uint64_t bodyId,
            const std::array<float, 3>& point) const override;

    private:
        struct OwnedScene
        {
            GrassSceneCellIdentity identity;
            std::vector<CollisionTriangle> triangles;
            std::vector<NgioBodyMetadata> bodies;
            CollisionBvh bvh;
        };

        [[nodiscard]] const OwnedScene* FindScene(
            const GrassSceneCellIdentity& identity) const noexcept;

        void ClearQueryWorkspace() const noexcept;

        [[nodiscard]] static bool IsValidIdentity(
            const GrassSceneCellIdentity& identity) noexcept;

        [[nodiscard]] static NgioSceneAvailabilityResult UnknownScene(
            const char* message);

        [[nodiscard]] static NgioHitBatchResult UnknownHitBatch(
            const char* message);

        bool built_{};
        std::size_t maximumQueryHits_{};
        std::vector<OwnedScene> scenes_;
        mutable std::vector<CollisionHit> queryHits_;
        mutable std::vector<std::uint32_t> queryPrimitiveIndices_;
        mutable std::vector<NgioRawHit> resultHits_;
    };
}
