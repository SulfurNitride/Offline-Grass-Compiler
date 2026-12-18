#include "ogc/NormalizedCollisionSceneProvider.h"

#include "ogc/CollisionCapsule.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::size_t kHardMaximumScenes = 256u;
        constexpr std::size_t kHardMaximumTriangles = 65536u;
        constexpr std::size_t kHardMaximumBodies = 65536u;
        constexpr std::size_t kHardMaximumInputBytes = 64u * 1024u * 1024u;
        constexpr std::size_t kHardMaximumQueryHits = 65536u;
        constexpr std::size_t kHardMaximumReturnedBodies = 65536u;
        constexpr std::size_t kHardMaximumBvhNodes = 131072u;

        [[nodiscard]] bool FormKeyLess(
            const FormKey& left,
            const FormKey& right) noexcept
        {
            if (left.plugin != right.plugin) {
                return left.plugin < right.plugin;
            }
            return left.localId < right.localId;
        }

        [[nodiscard]] bool SceneIdentityLess(
            const GrassSceneCellIdentity& left,
            const GrassSceneCellIdentity& right) noexcept
        {
            if (left.worldspace == right.worldspace) {
                if (left.cell == right.cell) {
                    if (left.coordinates[0] == right.coordinates[0]) {
                        return left.coordinates[1] < right.coordinates[1];
                    }
                    return left.coordinates[0] < right.coordinates[0];
                }
                return FormKeyLess(left.cell, right.cell);
            }
            return FormKeyLess(left.worldspace, right.worldspace);
        }

        [[nodiscard]] bool CheckedAdd(
            std::size_t& value,
            std::size_t amount) noexcept
        {
            if (amount > std::numeric_limits<std::size_t>::max() - value) {
                return false;
            }
            value += amount;
            return true;
        }

        [[nodiscard]] bool CheckedMultiply(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (left != 0u &&
                right > std::numeric_limits<std::size_t>::max() / left) {
                return false;
            }
            result = left * right;
            return true;
        }

        [[nodiscard]] bool CountBytes(
            std::size_t count,
            std::size_t elementSize,
            std::size_t& total) noexcept
        {
            std::size_t bytes = 0u;
            return CheckedMultiply(count, elementSize, bytes) &&
                CheckedAdd(total, bytes);
        }

        [[nodiscard]] bool ValidFormKey(const FormKey& key) noexcept
        {
            return !key.plugin.empty();
        }

        [[nodiscard]] bool FiniteVector(
            const std::array<float, 3>& value) noexcept
        {
            return std::isfinite(value[0]) && std::isfinite(value[1]) &&
                std::isfinite(value[2]);
        }

        [[nodiscard]] const NgioBodyMetadata* FindBody(
            std::span<const NgioBodyMetadata> bodies,
            std::uint64_t bodyId) noexcept
        {
            const auto iterator = std::lower_bound(
                bodies.begin(),
                bodies.end(),
                bodyId,
                [](const NgioBodyMetadata& body, std::uint64_t value) {
                    return body.bodyId < value;
                });
            if (iterator == bodies.end() || iterator->bodyId != bodyId) {
                return nullptr;
            }
            return &*iterator;
        }

        [[nodiscard]] bool ValidProviderLimits(
            const NormalizedCollisionProviderLimits& limits) noexcept
        {
            return limits.maximumScenes <= kHardMaximumScenes &&
                limits.maximumTriangles <= kHardMaximumTriangles &&
                limits.maximumBodies <= kHardMaximumBodies &&
                limits.maximumReturnedBodies != 0u &&
                limits.maximumReturnedBodies <= kHardMaximumReturnedBodies &&
                limits.maximumInputBytes != 0u &&
                limits.maximumInputBytes <= kHardMaximumInputBytes &&
                limits.maximumQueryHits != 0u &&
                limits.maximumQueryHits <= kHardMaximumQueryHits &&
                limits.bvhLimits.maximumTriangles != 0u &&
                limits.bvhLimits.maximumTriangles <= kHardMaximumTriangles &&
                limits.bvhLimits.maximumNodes != 0u &&
                limits.bvhLimits.maximumNodes <= kHardMaximumBvhNodes &&
                limits.bvhLimits.leafTriangleCount != 0u &&
                limits.bvhLimits.leafTriangleCount <= kHardMaximumTriangles;
        }

        [[nodiscard]] NormalizedCollisionProviderBuildResult BuildFailure(
            NormalizedCollisionProviderStatus status,
            std::size_t sceneIndex,
            std::size_t recordIndex,
            std::string error)
        {
            return { status, sceneIndex, recordIndex, std::move(error) };
        }

        [[nodiscard]] NormalizedCollisionProviderBuildResult AllocationFailure()
        {
            return {
                NormalizedCollisionProviderStatus::allocationFailure,
                0u,
                0u,
                {} };
        }

        [[nodiscard]] NormalizedCollisionProviderBuildResult LengthFailure()
        {
            return {
                NormalizedCollisionProviderStatus::resourceLimit,
                0u,
                0u,
                {} };
        }
    }

    NormalizedCollisionSceneProvider::~NormalizedCollisionSceneProvider() =
        default;

    NormalizedCollisionProviderBuildResult
        NormalizedCollisionSceneProvider::Build(
            std::span<const NormalizedCollisionSceneDefinition> definitions,
            const NormalizedCollisionProviderLimits& limits)
    {
        built_ = false;
        maximumQueryHits_ = 0u;
        scenes_.clear();
        queryHits_.clear();
        queryPrimitiveIndices_.clear();
        resultHits_.clear();

        if (!ValidProviderLimits(limits)) {
            return BuildFailure(
                NormalizedCollisionProviderStatus::resourceLimit,
                0u,
                0u,
                "normalized collision provider limits are invalid");
        }
        if (definitions.size() > limits.maximumScenes ||
            definitions.size() > std::numeric_limits<std::uint32_t>::max()) {
            return BuildFailure(
                NormalizedCollisionProviderStatus::resourceLimit,
                0u,
                0u,
                "normalized collision scene count exceeds its limit");
        }

        try {
            std::vector<OwnedScene> candidateScenes;
            candidateScenes.reserve(definitions.size());
            std::size_t totalTriangles = 0u;
            std::size_t totalBodies = 0u;
            std::size_t totalInputBytes = 0u;

            for (std::size_t sceneIndex = 0u;
                 sceneIndex < definitions.size();
                 ++sceneIndex) {
                const auto& definition = definitions[sceneIndex];
                if (!IsValidIdentity(definition.identity)) {
                    return BuildFailure(
                        NormalizedCollisionProviderStatus::invalidSceneIdentity,
                        sceneIndex,
                        0u,
                        "scene identity requires non-empty worldspace and cell FormKeys");
                }
                if (definition.triangles.size() > limits.maximumTriangles ||
                    definition.bodies.size() > limits.maximumBodies ||
                    definition.bodies.size() > limits.maximumReturnedBodies) {
                    return BuildFailure(
                        NormalizedCollisionProviderStatus::resourceLimit,
                        sceneIndex,
                        0u,
                        "scene geometry or body count exceeds its limit");
                }
                if (!CheckedAdd(totalTriangles, definition.triangles.size()) ||
                    !CheckedAdd(totalBodies, definition.bodies.size()) ||
                    totalTriangles > limits.maximumTriangles ||
                    totalBodies > limits.maximumBodies ||
                    !CountBytes(
                        definition.triangles.size(),
                        sizeof(CollisionTriangle),
                        totalInputBytes) ||
                    !CountBytes(
                        definition.bodies.size(),
                        sizeof(NgioBodyMetadata),
                        totalInputBytes) ||
                    !CheckedAdd(
                        totalInputBytes,
                        definition.identity.worldspace.plugin.size()) ||
                    !CheckedAdd(
                        totalInputBytes,
                        definition.identity.cell.plugin.size()) ||
                    totalInputBytes > limits.maximumInputBytes) {
                    return BuildFailure(
                        NormalizedCollisionProviderStatus::resourceLimit,
                        sceneIndex,
                        0u,
                        "normalized collision input exceeds its bounded byte or count limit");
                }
                for (const auto& body : definition.bodies) {
                    if (!CheckedAdd(totalInputBytes, body.reference ?
                            body.reference->plugin.size() : 0u) ||
                        !CheckedAdd(totalInputBytes, body.base ?
                            body.base->plugin.size() : 0u) ||
                        totalInputBytes > limits.maximumInputBytes) {
                        return BuildFailure(
                            NormalizedCollisionProviderStatus::resourceLimit,
                            sceneIndex,
                            0u,
                            "normalized collision metadata strings exceed the input byte limit");
                    }
                }

                OwnedScene scene;
                scene.identity = definition.identity;
                scene.triangles.assign(
                    definition.triangles.begin(), definition.triangles.end());
                scene.bodies.assign(
                    definition.bodies.begin(), definition.bodies.end());

                for (std::size_t bodyIndex = 0u;
                     bodyIndex < scene.bodies.size();
                     ++bodyIndex) {
                    const auto& body = scene.bodies[bodyIndex];
                    if (body.bodyId == 0u || body.collisionLayer >= 64u ||
                        (body.reference && !ValidFormKey(*body.reference)) ||
                        (body.base && !ValidFormKey(*body.base))) {
                        return BuildFailure(
                            NormalizedCollisionProviderStatus::invalidBody,
                            sceneIndex,
                            bodyIndex,
                            "body metadata has a reserved ID, invalid layer, or invalid optional FormKey");
                    }
                }
                std::sort(
                    scene.bodies.begin(),
                    scene.bodies.end(),
                    [](const NgioBodyMetadata& left,
                       const NgioBodyMetadata& right) {
                        return left.bodyId < right.bodyId;
                    });
                for (std::size_t bodyIndex = 1u;
                     bodyIndex < scene.bodies.size();
                     ++bodyIndex) {
                    if (scene.bodies[bodyIndex - 1u].bodyId ==
                        scene.bodies[bodyIndex].bodyId) {
                        return BuildFailure(
                            NormalizedCollisionProviderStatus::duplicateBodyIdentity,
                            sceneIndex,
                            bodyIndex,
                            "body metadata contains a duplicate stable body ID");
                    }
                }

                std::sort(
                    scene.triangles.begin(),
                    scene.triangles.end(),
                    [](const CollisionTriangle& left,
                       const CollisionTriangle& right) {
                        return left.key < right.key;
                    });
                std::vector<bool> usedBodies(scene.bodies.size(), false);
                for (std::size_t triangleIndex = 0u;
                     triangleIndex < scene.triangles.size();
                     ++triangleIndex) {
                    const auto& triangle = scene.triangles[triangleIndex];
                    const auto validation =
                        ValidateCollisionTriangle(triangle);
                    if (!validation) {
                        return BuildFailure(
                            NormalizedCollisionProviderStatus::invalidTriangle,
                            sceneIndex,
                            triangleIndex,
                            validation.error);
                    }
                    if (triangle.key.body == 0u) {
                        return BuildFailure(
                            NormalizedCollisionProviderStatus::invalidTriangle,
                            sceneIndex,
                            triangleIndex,
                            "triangle body identity zero is reserved");
                    }
                    const auto body = FindBody(scene.bodies, triangle.key.body);
                    if (body == nullptr) {
                        return BuildFailure(
                            NormalizedCollisionProviderStatus::missingBodyMetadata,
                            sceneIndex,
                            triangleIndex,
                            "triangle references a body without metadata");
                    }
                    const auto bodyIndex = static_cast<std::size_t>(
                        body - scene.bodies.data());
                    usedBodies[bodyIndex] = true;
                }
                for (std::size_t bodyIndex = 0u;
                     bodyIndex < usedBodies.size();
                     ++bodyIndex) {
                    if (!usedBodies[bodyIndex]) {
                        return BuildFailure(
                            NormalizedCollisionProviderStatus::unusedBodyMetadata,
                            sceneIndex,
                            bodyIndex,
                            "body metadata is not referenced by any triangle");
                    }
                }

                if (!scene.triangles.empty()) {
                    const auto bvh = scene.bvh.Build(
                        scene.triangles,
                        limits.bvhLimits);
                    if (!bvh) {
                        NormalizedCollisionProviderStatus status =
                            NormalizedCollisionProviderStatus::bvhFailure;
                        if (bvh.status == CollisionBvhStatus::resourceLimit ||
                            bvh.status == CollisionBvhStatus::arithmeticOverflow) {
                            status = NormalizedCollisionProviderStatus::resourceLimit;
                        } else if (bvh.status == CollisionBvhStatus::duplicateIdentity) {
                            status = NormalizedCollisionProviderStatus::invalidTriangle;
                        } else if (bvh.status == CollisionBvhStatus::allocationFailure) {
                            status = NormalizedCollisionProviderStatus::allocationFailure;
                        }
                        return BuildFailure(
                            status,
                            sceneIndex,
                            bvh.triangleIndex,
                            bvh.error.empty() ?
                                "normalized collision BVH build failed" : bvh.error);
                    }
                }
                candidateScenes.push_back(std::move(scene));
            }

            std::sort(
                candidateScenes.begin(),
                candidateScenes.end(),
                [](const OwnedScene& left, const OwnedScene& right) {
                    return SceneIdentityLess(left.identity, right.identity);
                });
            for (std::size_t sceneIndex = 1u;
                 sceneIndex < candidateScenes.size();
                 ++sceneIndex) {
                if (candidateScenes[sceneIndex - 1u].identity ==
                    candidateScenes[sceneIndex].identity) {
                    return BuildFailure(
                        NormalizedCollisionProviderStatus::duplicateSceneIdentity,
                        sceneIndex,
                        0u,
                        "normalized collision scene identities must be unique");
                }
            }

            queryHits_.reserve(limits.maximumQueryHits);
            queryHits_.resize(limits.maximumQueryHits);
            queryPrimitiveIndices_.reserve(limits.maximumTriangles);
            queryPrimitiveIndices_.resize(limits.maximumTriangles);
            resultHits_.reserve(limits.maximumQueryHits);
            scenes_ = std::move(candidateScenes);
            maximumQueryHits_ = limits.maximumQueryHits;
            built_ = true;
            return BuildFailure(
                NormalizedCollisionProviderStatus::ready,
                scenes_.size(),
                0u,
                {});
        } catch (const std::bad_alloc&) {
            built_ = false;
            maximumQueryHits_ = 0u;
            scenes_.clear();
            queryHits_.clear();
            queryPrimitiveIndices_.clear();
            resultHits_.clear();
            return AllocationFailure();
        } catch (const std::length_error&) {
            built_ = false;
            maximumQueryHits_ = 0u;
            scenes_.clear();
            queryHits_.clear();
            queryPrimitiveIndices_.clear();
            resultHits_.clear();
            return LengthFailure();
        }
    }

    bool NormalizedCollisionSceneProvider::IsValidIdentity(
        const GrassSceneCellIdentity& identity) noexcept
    {
        return ValidFormKey(identity.worldspace) && ValidFormKey(identity.cell);
    }

    const NormalizedCollisionSceneProvider::OwnedScene*
        NormalizedCollisionSceneProvider::FindScene(
            const GrassSceneCellIdentity& identity) const noexcept
    {
        const auto iterator = std::lower_bound(
            scenes_.begin(),
            scenes_.end(),
            identity,
            [](const OwnedScene& scene, const GrassSceneCellIdentity& value) {
                return SceneIdentityLess(scene.identity, value);
            });
        if (iterator == scenes_.end() || !(iterator->identity == identity)) {
            return nullptr;
        }
        return &*iterator;
    }

    void NormalizedCollisionSceneProvider::ClearQueryWorkspace() const noexcept
    {
        resultHits_.clear();
    }

    NgioSceneAvailabilityResult
        NormalizedCollisionSceneProvider::UnknownScene(const char* message)
    {
        return {
            NgioProviderStatus::unsupported,
            nullptr,
            message };
    }

    NgioHitBatchResult
        NormalizedCollisionSceneProvider::UnknownHitBatch(const char* message)
    {
        return {
            NgioProviderStatus::unsupported,
            nullptr,
            {},
            {},
            message,
            std::nullopt };
    }

    NgioSceneAvailabilityResult NormalizedCollisionSceneProvider::CheckScene(
        const GrassSceneCellIdentity& identity) const
    {
        ClearQueryWorkspace();
        if (!built_) {
            return UnknownScene(
                "normalized collision provider has not completed a successful build");
        }
        if (!IsValidIdentity(identity)) {
            return {
                NgioProviderStatus::invalidInput,
                nullptr,
                "scene identity requires non-empty worldspace and cell FormKeys" };
        }
        const auto* scene = FindScene(identity);
        if (scene == nullptr) {
            return UnknownScene(
                "normalized collision provider does not know this scene identity");
        }
        return {
            NgioProviderStatus::ready,
            &scene->identity,
            {} };
    }

    NgioTextureSampleResult
        NormalizedCollisionSceneProvider::SampleLandscapeTexture(
            const GrassSceneCellIdentity& owner,
            const std::array<float, 3>& position) const
    {
        ClearQueryWorkspace();
        const auto scene = built_ && IsValidIdentity(owner) ? FindScene(owner) :
            nullptr;
        if (!built_) {
            return {
                NgioProviderStatus::unsupported,
                nullptr,
                {},
                "normalized collision provider has not completed a successful build" };
        }
        if (!IsValidIdentity(owner) || !FiniteVector(position)) {
            return {
                NgioProviderStatus::invalidInput,
                nullptr,
                {},
                "texture sample requires a valid finite scene position" };
        }
        if (scene == nullptr) {
            return {
                NgioProviderStatus::unsupported,
                nullptr,
                {},
                "normalized collision provider does not know this scene identity" };
        }
        return {
            NgioProviderStatus::unsupported,
            &scene->identity,
            {},
            "normalized collision provider does not implement texture sampling" };
    }

    NgioHitBatchResult NormalizedCollisionSceneProvider::QueryRay(
        const GrassSceneCellIdentity& active,
        const NgioCastRequest& request) const
    {
        ClearQueryWorkspace();
        if (!built_) {
            return UnknownHitBatch(
                "normalized collision provider has not completed a successful build");
        }
        if (!IsValidIdentity(active)) {
            return {
                NgioProviderStatus::invalidInput,
                nullptr,
                {},
                {},
                "ray query requires a valid active scene identity",
                std::nullopt };
        }
        const auto* scene = FindScene(active);
        if (scene == nullptr) {
            return UnknownHitBatch(
                "normalized collision provider does not know this scene identity");
        }
        const auto knownPrefix = [&scene](NgioProviderStatus status,
                                          std::string error) {
            return NgioHitBatchResult{
                status,
                &scene->identity,
                {},
                {},
                std::move(error),
                std::nullopt };
        };

        if (request.shape != NgioCastShape::ray ||
            !FiniteVector(request.start) || !FiniteVector(request.end) ||
            !FiniteVector(request.halfExtents) ||
            !std::isfinite(request.capsuleRadius) ||
            !std::isfinite(request.verticalSpan)) {
            return knownPrefix(
                NgioProviderStatus::invalidInput,
                "normalized ray query contains a non-ray or non-finite request");
        }
        if (request.halfExtents[0] != 0.0f ||
            request.halfExtents[1] != 0.0f ||
            request.halfExtents[2] != 0.0f ||
            request.capsuleRadius != 0.0f ||
            request.verticalSpan <= 0.0f ||
            request.start == request.end) {
            return knownPrefix(
                NgioProviderStatus::invalidInput,
                "normalized ray query requires zero extents, a positive span, and distinct endpoints");
        }

        if (scene->triangles.empty()) {
            return knownPrefix(
                NgioProviderStatus::noHit,
                {});
        }

        const CollisionRay ray{ request.start, request.end };
        const auto query = scene->bvh.Query(
            ray,
            std::span<CollisionHit>(queryHits_.data(), queryHits_.size()),
            MakeNormalizedCollisionRayQueryOptions());
        if (query.status == CollisionQueryStatus::noHit) {
            return knownPrefix(NgioProviderStatus::noHit, {});
        }
        if (query.status != CollisionQueryStatus::ready) {
            return knownPrefix(
                NgioProviderStatus::unsupported,
                query.error.empty() ?
                    "normalized collision ray query exceeded provider bounds" :
                    query.error);
        }

        for (std::size_t hitIndex = 0u;
             hitIndex < query.hitCount;
             ++hitIndex) {
            const auto& hit = queryHits_[hitIndex];
            if (!std::isfinite(hit.fraction) || hit.fraction < 0.0f ||
                hit.fraction > 1.0f || !FiniteVector(hit.position) ||
                !FiniteVector(hit.normal) || hit.key.body == 0u) {
                return knownPrefix(
                    NgioProviderStatus::unsupported,
                    "normalized collision BVH returned malformed hit data");
            }
            const auto* body = FindBody(scene->bodies, hit.key.body);
            if (body == nullptr) {
                return knownPrefix(
                    NgioProviderStatus::unsupported,
                    "normalized collision hit has no body metadata");
            }
            resultHits_.push_back({
                hit.key.body,
                hitIndex + 1u,
                hit.fraction,
                hit.position,
                hit.normal,
                NgioHitGeometryKind::rayContact });
        }
        return {
            NgioProviderStatus::ready,
            &scene->identity,
            std::span<const NgioRawHit>(resultHits_.data(), resultHits_.size()),
            std::span<const NgioBodyMetadata>(
                scene->bodies.data(), scene->bodies.size()),
            {},
            std::nullopt };
    }

    NgioHitBatchResult NormalizedCollisionSceneProvider::QueryPhantom(
        const GrassSceneCellIdentity& owner,
        const NgioCastRequest& request) const
    {
        ClearQueryWorkspace();
        if (!built_) {
            return UnknownHitBatch(
                "normalized collision provider has not completed a successful build");
        }
        if (!IsValidIdentity(owner)) {
            return {
                NgioProviderStatus::invalidInput,
                nullptr,
                {},
                {},
                "phantom query requires a valid owner scene identity",
                std::nullopt };
        }
        const auto* scene = FindScene(owner);
        if (scene == nullptr) {
            return UnknownHitBatch(
                "normalized collision provider does not know this scene identity");
        }
        if (request.shape == NgioCastShape::box) {
            return {
                NgioProviderStatus::unsupported,
                &scene->identity,
                {},
                {},
                "normalized collision provider does not implement box phantoms",
                std::nullopt };
        }
        if (request.shape != NgioCastShape::capsule) {
            return {
                NgioProviderStatus::invalidInput,
                &scene->identity,
                {},
                {},
                "normalized phantom query requires a capsule shape",
                std::nullopt };
        }
        if (!FiniteVector(request.start) || !FiniteVector(request.end) ||
            !FiniteVector(request.halfExtents) ||
            !std::isfinite(request.capsuleRadius) ||
            !std::isfinite(request.verticalSpan)) {
            return {
                NgioProviderStatus::invalidInput,
                &scene->identity,
                {},
                {},
                "normalized capsule phantom contains non-finite dimensions",
                std::nullopt };
        }
        if (request.start == request.end || request.capsuleRadius <= 0.0F ||
            request.verticalSpan <= 0.0F ||
            request.halfExtents[0] != request.capsuleRadius ||
            request.halfExtents[1] != request.capsuleRadius ||
            request.halfExtents[2] != request.verticalSpan * 0.5F) {
            return {
                NgioProviderStatus::invalidInput,
                &scene->identity,
                {},
                {},
                "normalized capsule phantom dimensions are inconsistent",
                std::nullopt };
        }
        if (scene->triangles.empty()) {
            return {
                NgioProviderStatus::noHit,
                &scene->identity,
                {},
                {},
                {},
                std::size_t{ 0u } };
        }

        const auto saturating = [](double value) noexcept {
            constexpr double maxFloat =
                static_cast<double>((std::numeric_limits<float>::max)());
            if (value > maxFloat) {
                return (std::numeric_limits<float>::max)();
            }
            if (value < -maxFloat) {
                return -(std::numeric_limits<float>::max)();
            }
            return static_cast<float>(value);
        };
        CollisionAabb bounds{};
        for (std::size_t axis = 0u; axis < 3u; ++axis) {
            const auto start = static_cast<double>(request.start[axis]);
            const auto end = static_cast<double>(request.end[axis]);
            const auto radius = static_cast<double>(request.capsuleRadius);
            bounds.minimum[axis] = saturating((std::min)(start, end) - radius);
            bounds.maximum[axis] = saturating((std::max)(start, end) + radius);
        }
        const auto broadphase = scene->bvh.QueryAabb(
            bounds,
            std::span<std::uint32_t>(queryPrimitiveIndices_.data(),
                queryPrimitiveIndices_.size()));
        if (broadphase.status == CollisionQueryStatus::noHit) {
            return {
                NgioProviderStatus::noHit,
                &scene->identity,
                {},
                {},
                {},
                std::size_t{ 0u } };
        }
        if (broadphase.status != CollisionQueryStatus::ready) {
            return {
                NgioProviderStatus::unsupported,
                &scene->identity,
                {},
                {},
                broadphase.error.empty() ?
                    "normalized capsule broad phase exceeded provider bounds" :
                    broadphase.error,
                std::nullopt };
        }
        std::sort(
            queryPrimitiveIndices_.begin(),
            queryPrimitiveIndices_.begin() +
                static_cast<std::ptrdiff_t>(broadphase.hitCount),
            [&scene](std::uint32_t left, std::uint32_t right) noexcept {
                return scene->triangles[left].key < scene->triangles[right].key;
            });
        std::uint64_t previousBody = 0u;
        bool bodyGroup = false;
        bool bodyPublished = false;
        for (std::size_t index = 0u; index < broadphase.hitCount; ++index) {
            const auto primitive = queryPrimitiveIndices_[index];
            if (primitive >= scene->triangles.size()) {
                return {
                    NgioProviderStatus::unsupported,
                    &scene->identity,
                    {},
                    {},
                    "normalized capsule broad phase returned an invalid primitive",
                    std::nullopt };
            }
            const auto& triangle = scene->triangles[primitive];
            if (!bodyGroup || triangle.key.body != previousBody) {
                previousBody = triangle.key.body;
                bodyGroup = true;
                bodyPublished = false;
            }
            if (bodyPublished) {
                continue;
            }
            const auto overlap = ClassifyNormalizedCapsuleTriangleOverlap(
                CollisionCapsule{ request.start, request.end,
                    request.capsuleRadius }, triangle);
            if (overlap.status == CollisionCapsuleOverlapStatus::arithmeticOverflow) {
                return {
                    NgioProviderStatus::unsupported,
                    &scene->identity,
                    {},
                    {},
                    overlap.error.empty() ?
                        "normalized capsule narrow phase overflowed" : overlap.error,
                    std::nullopt };
            }
            if (overlap.status == CollisionCapsuleOverlapStatus::invalidInput) {
                return {
                    NgioProviderStatus::unsupported,
                    &scene->identity,
                    {},
                    {},
                    overlap.error.empty() ?
                        "normalized capsule narrow phase rejected scene geometry" :
                        overlap.error,
                    std::nullopt };
            }
            if (!overlap) {
                continue;
            }
            if (resultHits_.size() >= maximumQueryHits_) {
                return {
                    NgioProviderStatus::unsupported,
                    &scene->identity,
                    {},
                    {},
                    "normalized capsule phantom hit workspace is exhausted",
                    std::nullopt };
            }
            resultHits_.push_back({
                triangle.key.body,
                resultHits_.size() + 1u,
                0.0F,
                {},
                {},
                NgioHitGeometryKind::phantomBodyPair });
            bodyPublished = true;
        }
        if (resultHits_.empty()) {
            return {
                NgioProviderStatus::noHit,
                &scene->identity,
                {},
                {},
                {},
                broadphase.hitCount };
        }
        return {
            NgioProviderStatus::ready,
            &scene->identity,
            std::span<const NgioRawHit>(resultHits_.data(), resultHits_.size()),
            std::span<const NgioBodyMetadata>(
                scene->bodies.data(), scene->bodies.size()),
            {},
            broadphase.hitCount };
    }

    NgioVisualShapeResult
        NormalizedCollisionSceneProvider::ClassifyNearestVisualShape(
            const GrassSceneCellIdentity& active,
            std::uint64_t bodyId,
            const std::array<float, 3>& point) const
    {
        ClearQueryWorkspace();
        (void)bodyId;
        (void)point;
        if (!built_) {
            return {
                NgioProviderStatus::unsupported,
                {},
                {},
                false,
                "normalized collision provider has not completed a successful build" };
        }
        if (!IsValidIdentity(active) || !FiniteVector(point) || bodyId == 0u) {
            return {
                NgioProviderStatus::invalidInput,
                {},
                {},
                false,
                "visual classification requires a valid identity, body, and finite point" };
        }
        const auto* scene = FindScene(active);
        if (scene == nullptr) {
            return {
                NgioProviderStatus::unsupported,
                {},
                {},
                false,
                "normalized collision provider does not know this scene identity" };
        }
        return {
            NgioProviderStatus::unsupported,
            {},
            {},
            false,
            "normalized collision provider does not implement visual-shape classification" };
    }

    std::size_t NormalizedCollisionSceneProvider::QueryHitWorkspaceCapacity()
        const noexcept
    {
        return maximumQueryHits_;
    }

    std::optional<std::size_t>
        NormalizedCollisionSceneProvider::SceneTriangleCount(
            const GrassSceneCellIdentity& identity) const noexcept
    {
        if (!built_) {
            return std::nullopt;
        }
        const auto* scene = FindScene(identity);
        return scene == nullptr ?
            std::nullopt : std::optional<std::size_t>(scene->triangles.size());
    }

    std::optional<std::size_t>
        NormalizedCollisionSceneProvider::SceneBodyCount(
            const GrassSceneCellIdentity& identity) const noexcept
    {
        if (!built_) {
            return std::nullopt;
        }
        const auto* scene = FindScene(identity);
        return scene == nullptr ?
            std::nullopt : std::optional<std::size_t>(scene->bodies.size());
    }
}
