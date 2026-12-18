#include "ogc/NgioCollisionSceneQuery.h"

#include "ogc/GrassPlacement.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ogc
{
    struct NgioCollisionSceneQuery::OwnedSettings final : NgioCollisionSettings
    {
        struct OwnedVisualRule
        {
            FormKey base;
            bool steep{};
            std::vector<std::string> ordinaryNames;
            std::vector<std::string> allowedNames;
            std::vector<std::string> blockedNames;
            std::vector<std::string_view> ordinaryViews;
            std::vector<std::string_view> allowedViews;
            std::vector<std::string_view> blockedViews;
        };

        std::vector<FormKey> ignoredGrassOwned;
        std::vector<FormKey> ignoredBasesOwned;
        std::vector<FormKey> ignoredTexturesOwned;
        std::vector<FormKey> cliffBasesOwned;
        std::vector<OwnedVisualRule> visualStorage;
        std::vector<NgioVisualShapeRule> visualRulesOwned;

        explicit OwnedSettings(const NgioCollisionSettings& source) :
            NgioCollisionSettings(source),
            ignoredGrassOwned(source.ignoredGrass.begin(), source.ignoredGrass.end()),
            ignoredBasesOwned(source.ignoredBases.begin(), source.ignoredBases.end()),
            ignoredTexturesOwned(source.ignoredTextures.begin(), source.ignoredTextures.end()),
            cliffBasesOwned(source.cliffBases.begin(), source.cliffBases.end())
        {
            const auto lessForm = [](const FormKey& left, const FormKey& right) {
                if (left.plugin != right.plugin) {
                    return left.plugin < right.plugin;
                }
                return left.localId < right.localId;
            };
            std::sort(ignoredGrassOwned.begin(), ignoredGrassOwned.end(), lessForm);
            std::sort(ignoredBasesOwned.begin(), ignoredBasesOwned.end(), lessForm);
            std::sort(ignoredTexturesOwned.begin(), ignoredTexturesOwned.end(), lessForm);
            std::sort(cliffBasesOwned.begin(), cliffBasesOwned.end(), lessForm);

            visualStorage.reserve(source.visualRules.size());
            for (const auto& sourceRule : source.visualRules) {
                OwnedVisualRule owned{};
                owned.base = sourceRule.base;
                owned.steep = sourceRule.steep;
                owned.ordinaryNames.reserve(sourceRule.ordinaryIgnoredNames.size());
                owned.allowedNames.reserve(sourceRule.cliffAllowedNames.size());
                owned.blockedNames.reserve(sourceRule.cliffBlockedNames.size());
                for (const auto name : sourceRule.ordinaryIgnoredNames) {
                    owned.ordinaryNames.emplace_back(name);
                }
                for (const auto name : sourceRule.cliffAllowedNames) {
                    owned.allowedNames.emplace_back(name);
                }
                for (const auto name : sourceRule.cliffBlockedNames) {
                    owned.blockedNames.emplace_back(name);
                }
                owned.ordinaryViews.reserve(owned.ordinaryNames.size());
                owned.allowedViews.reserve(owned.allowedNames.size());
                owned.blockedViews.reserve(owned.blockedNames.size());
                for (const auto& name : owned.ordinaryNames) {
                    owned.ordinaryViews.emplace_back(name);
                }
                for (const auto& name : owned.allowedNames) {
                    owned.allowedViews.emplace_back(name);
                }
                for (const auto& name : owned.blockedNames) {
                    owned.blockedViews.emplace_back(name);
                }
                visualStorage.push_back(std::move(owned));
            }

            visualRulesOwned.reserve(visualStorage.size());
            for (const auto& owned : visualStorage) {
                visualRulesOwned.push_back({ owned.base,
                    owned.ordinaryViews, owned.allowedViews, owned.blockedViews,
                    owned.steep });
            }
            std::stable_sort(visualRulesOwned.begin(), visualRulesOwned.end(),
                lessFormRule);

            ignoredGrass = std::span<const FormKey>(ignoredGrassOwned);
            ignoredBases = std::span<const FormKey>(ignoredBasesOwned);
            ignoredTextures = std::span<const FormKey>(ignoredTexturesOwned);
            cliffBases = std::span<const FormKey>(cliffBasesOwned);
            visualRules = std::span<const NgioVisualShapeRule>(visualRulesOwned);
        }

    private:
        static bool lessFormRule(
            const NgioVisualShapeRule& left,
            const NgioVisualShapeRule& right) noexcept
        {
            if (left.base.plugin != right.base.plugin) {
                return left.base.plugin < right.base.plugin;
            }
            return left.base.localId < right.base.localId;
        }
    };

    namespace
    {
        // The adapter's cross-toolchain decision arithmetic is binary64, not
        // long double (which has different widths on common hosts).
        static_assert(std::numeric_limits<double>::is_iec559);
        static_assert(std::numeric_limits<double>::radix == 2);
        static_assert(std::numeric_limits<double>::digits == 53);

        // These caps bound both provider memory exposure and the amount of
        // linear work in a single candidate. Body lookup and form filtering
        // below are binary searches over sorted records, so hit*body and
        // body*body scans are not permitted.
        constexpr std::size_t kHardMaximumHits = 65536u;
        constexpr std::size_t kHardMaximumBodies = 65536u;
        constexpr std::size_t kHardMaximumSettingsEntries = 65536u;
        constexpr std::size_t kHardMaximumStringLength = 4096u;
        constexpr std::size_t kHardMaximumSettingsBytes = 4u * 1024u * 1024u;
        constexpr float kDefaultHalfSpan = 20.0F;
        constexpr float kCliffRayHeight = 600.0F;
        constexpr float kSupportTolerance = 20.0F;
        constexpr float kUnitNormalTolerance = 0.001F;
        constexpr float kDegreesToRadians = 0.017453292384743690F;

        [[nodiscard]] bool IsFinite(float value) noexcept
        {
            return std::isfinite(value);
        }

        [[nodiscard]] bool IsFinite(
            const std::array<float, 3>& value) noexcept
        {
            return IsFinite(value[0]) && IsFinite(value[1]) &&
                IsFinite(value[2]);
        }

        [[nodiscard]] bool IsBoundedFormKey(const FormKey& key) noexcept
        {
            return key.plugin.size() <= kHardMaximumStringLength;
        }

        [[nodiscard]] bool CanOwnSettings(
            const NgioCollisionSettings& settings) noexcept
        {
            if (settings.ignoredGrass.size() > kHardMaximumSettingsEntries ||
                settings.ignoredBases.size() > kHardMaximumSettingsEntries ||
                settings.ignoredTextures.size() > kHardMaximumSettingsEntries ||
                settings.cliffBases.size() > kHardMaximumSettingsEntries ||
                settings.visualRules.size() > kHardMaximumSettingsEntries) {
                return false;
            }
            std::size_t bytes = 0u;
            const auto addBytes = [&bytes](std::size_t count) noexcept {
                if (count > kHardMaximumSettingsBytes - bytes) {
                    return false;
                }
                bytes += count;
                return true;
            };
            const auto addKey = [&addBytes](const FormKey& key) noexcept {
                return IsBoundedFormKey(key) && addBytes(key.plugin.size());
            };
            const auto addKeys = [&addKey](std::span<const FormKey> keys) noexcept {
                for (const auto& key : keys) {
                    if (!addKey(key)) {
                        return false;
                    }
                }
                return true;
            };
            if (!addKeys(settings.ignoredGrass) ||
                !addKeys(settings.ignoredBases) ||
                !addKeys(settings.ignoredTextures) ||
                !addKeys(settings.cliffBases)) {
                return false;
            }
            for (const auto& rule : settings.visualRules) {
                if (!addKey(rule.base)) {
                    return false;
                }
                const auto addNames = [&addBytes](
                    std::span<const std::string_view> names) noexcept {
                    for (const auto name : names) {
                        if (name.size() > kHardMaximumStringLength ||
                            !addBytes(name.size())) {
                            return false;
                        }
                    }
                    return true;
                };
                if (!addNames(rule.ordinaryIgnoredNames) ||
                    !addNames(rule.cliffAllowedNames) ||
                    !addNames(rule.cliffBlockedNames)) {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] bool IsValidFormKey(const FormKey& key) noexcept
        {
            return !key.plugin.empty();
        }

        [[nodiscard]] bool IsValidIdentity(
            const GrassSceneCellIdentity& identity) noexcept
        {
            return IsValidFormKey(identity.worldspace) &&
                IsValidFormKey(identity.cell);
        }

        [[nodiscard]] bool IsValidMode(NgioRayCastMode mode) noexcept
        {
            switch (mode) {
            case NgioRayCastMode::legacyRay:
            case NgioRayCastMode::capsule:
            case NgioRayCastMode::box:
                return true;
            case NgioRayCastMode::unknown:
                return false;
            }
            return false;
        }

        [[nodiscard]] bool IsValidCliffWaterPolicy(
            NgioCliffWaterPolicy policy) noexcept
        {
            switch (policy) {
            case NgioCliffWaterPolicy::unknown:
            case NgioCliffWaterPolicy::projectBelowOnlyModes:
                return true;
            }
            return false;
        }

        [[nodiscard]] bool IsValidEndpointPolicy(
            NgioEndpointPolicy policy) noexcept
        {
            switch (policy) {
            case NgioEndpointPolicy::unknown:
            case NgioEndpointPolicy::inclusiveNormalized:
                return true;
            }
            return false;
        }

        [[nodiscard]] bool IsValidBackfacePolicy(
            NgioBackfacePolicy policy) noexcept
        {
            switch (policy) {
            case NgioBackfacePolicy::unknown:
            case NgioBackfacePolicy::providerResolved:
                return true;
            }
            return false;
        }

        [[nodiscard]] bool IsValidProviderStatus(
            NgioProviderStatus status) noexcept
        {
            switch (status) {
            case NgioProviderStatus::ready:
            case NgioProviderStatus::noHit:
            case NgioProviderStatus::unsupported:
            case NgioProviderStatus::queryError:
            case NgioProviderStatus::invalidInput:
                return true;
            }
            return false;
        }

        [[nodiscard]] GrassSceneQueryResult Failure(
            GrassSceneQueryStatus status,
            std::string error)
        {
            GrassSceneQueryResult result{};
            result.status = status;
            result.error = std::move(error);
            return result;
        }

        [[nodiscard]] GrassSceneQueryResult Accepted(bool forceFit = false)
            noexcept
        {
            GrassSceneQueryResult result{};
            result.status = GrassSceneQueryStatus::accepted;
            result.forceFitToSlope = forceFit;
            return result;
        }

        [[nodiscard]] GrassSceneQueryResult Relocated(
            float height,
            const std::array<float, 3>& normal,
            bool forceFit) noexcept
        {
            GrassSceneQueryResult result{};
            result.status = GrassSceneQueryStatus::relocated;
            result.relocatedHeight = height;
            result.relocatedNormal = normal;
            result.forceFitToSlope = forceFit;
            return result;
        }

        [[nodiscard]] GrassSceneQueryResult ProviderFailure(
            NgioProviderStatus status,
            std::string error)
        {
            if (error.empty()) {
                error = "scene provider returned an empty error";
            }
            if (status == NgioProviderStatus::queryError) {
                return Failure(GrassSceneQueryStatus::queryError,
                    std::move(error));
            }
            return Failure(GrassSceneQueryStatus::unsupported,
                std::move(error));
        }

        [[nodiscard]] bool FormKeyLess(
            const FormKey& left,
            const FormKey& right) noexcept
        {
            if (left.plugin != right.plugin) {
                return left.plugin < right.plugin;
            }
            return left.localId < right.localId;
        }

        [[nodiscard]] bool Contains(
            std::span<const FormKey> keys,
            const FormKey& value) noexcept
        {
            return std::binary_search(keys.begin(), keys.end(), value,
                FormKeyLess);
        }

        [[nodiscard]] std::string ProviderError(
            std::string_view operation,
            std::string error);

        [[nodiscard]] bool MatchesVisualName(
            const NgioVisualShapeResult& result,
            std::string_view configured) noexcept
        {
            if (!result.nearestShapePresent) {
                return false;
            }
            if (result.nearestShapeName == configured) {
                return true;
            }
            if (result.baseObjectName.empty()) {
                return false;
            }
            const auto requiredLength = result.baseObjectName.size() + 1u +
                configured.size();
            if (result.nearestShapeName.size() != requiredLength ||
                result.nearestShapeName.substr(0u,
                    result.baseObjectName.size()) != result.baseObjectName ||
                result.nearestShapeName[result.baseObjectName.size()] != ':' ) {
                return false;
            }
            return result.nearestShapeName.substr(
                       result.baseObjectName.size() + 1u) == configured;
        }

        struct VisualMatch
        {
            bool valid{};
            GrassSceneQueryResult failure{};
            bool matched{};
        };

        [[nodiscard]] VisualMatch MatchVisualResult(
            const NgioVisualShapeResult& result,
            std::string_view configured,
            std::string_view operation)
        {
            if (result.status != NgioProviderStatus::ready) {
                return { false, ProviderFailure(result.status,
                                  ProviderError(operation, result.error)), false };
            }
            if (result.nearestShapePresent && result.nearestShapeName.empty()) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                                  std::string(operation) +
                                      " returned an empty present shape name"), false };
            }
            if (!result.nearestShapePresent && !result.nearestShapeName.empty()) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                                  std::string(operation) +
                                      " returned a name for an absent nearest shape"), false };
            }
            return { true, {}, MatchesVisualName(result, configured) };
        }

        [[nodiscard]] bool IsUnitNormal(
            const std::array<float, 3>& normal) noexcept
        {
            // This is the existing GrassSceneQuery relocation tolerance.  Do
            // not normalize: the source negates and returns its float normal.
            const float lengthSquared = normal[0] * normal[0] +
                normal[1] * normal[1] + normal[2] * normal[2];
            return IsFinite(lengthSquared) &&
                std::abs(lengthSquared - 1.0F) <= kUnitNormalTolerance;
        }

        [[nodiscard]] float DegreesToRadians(
            std::uint8_t degrees) noexcept
        {
            return static_cast<float>(degrees) * kDegreesToRadians;
        }

        [[nodiscard]] const NgioVisualShapeRule* FindVisualRule(
            std::span<const NgioVisualShapeRule> rules,
            const FormKey& base) noexcept
        {
            const auto it = std::lower_bound(rules.begin(), rules.end(), base,
                [](const NgioVisualShapeRule& rule, const FormKey& key) {
                    return FormKeyLess(rule.base, key);
                });
            if (it != rules.end() && it->base == base) {
                return &*it;
            }
            return nullptr;
        }

        [[nodiscard]] bool HasRequiredVisualClassification(
            const NgioVisualShapeRule& rule) noexcept
        {
            return !rule.ordinaryIgnoredNames.empty() ||
                !rule.cliffAllowedNames.empty() ||
                !rule.cliffBlockedNames.empty();
        }

        [[nodiscard]] std::string ProviderError(
            std::string_view operation,
            std::string error)
        {
            if (error.empty()) {
                error = std::string(operation) + " returned no explanation";
            }
            return error;
        }

        struct SettingsValidation
        {
            bool valid{};
            std::string error;
        };

        [[nodiscard]] SettingsValidation ValidateSettings(
            const NgioCollisionSettings& settings)
        {
            const bool needsRaySemantics = settings.rayCastEnabled ||
                settings.cliffsEnabled;
            const auto modeValue = static_cast<unsigned>(settings.rayCastMode);
            const bool recognizedMode = IsValidMode(settings.rayCastMode) ||
                modeValue == static_cast<unsigned>(NgioRayCastMode::unknown);
            if (!recognizedMode) {
                return { false, "NGIO ray-cast mode is not a supported value" };
            }
            if (!IsValidCliffWaterPolicy(settings.cliffWaterPolicy)) {
                return { false, "NGIO cliff water policy is not a supported value" };
            }
            if (!IsValidEndpointPolicy(settings.endpointPolicy) ||
                !IsValidBackfacePolicy(settings.backfacePolicy)) {
                return { false, "NGIO ray endpoint/backface policy is invalid" };
            }
            if (needsRaySemantics && !IsValidMode(settings.rayCastMode)) {
                return { false, "NGIO ray-cast mode is unresolved" };
            }
            if (needsRaySemantics &&
                (!IsFinite(settings.rayDepth) || settings.rayDepth < 0.0F ||
                    !IsFinite(settings.rayHeight) || settings.rayHeight <= 0.0F)) {
                return { false, "NGIO ray depth/height is not finite or positive" };
            }
            if (needsRaySemantics && (!IsFinite(settings.textureWidth) ||
                settings.textureWidth < 0.0F)) {
                return { false, "NGIO texture width is not finite or nonnegative" };
            }
            if (needsRaySemantics && settings.widthOverride &&
                (!IsFinite(*settings.widthOverride) ||
                    *settings.widthOverride <= 0.0F)) {
                return { false, "NGIO width override is not finite or positive" };
            }
            if (needsRaySemantics && (!settings.widthMultiplier ||
                !IsFinite(*settings.widthMultiplier) ||
                *settings.widthMultiplier <= 0.0F)) {
                return { false,
                    "NGIO width multiplier is unresolved, non-finite, or nonpositive" };
            }
            if (needsRaySemantics && !settings.collisionLayerMask) {
                return { false,
                    "NGIO collision layer mask is unresolved" };
            }
            if (settings.maximumHits == 0u ||
                settings.maximumHits > kHardMaximumHits ||
                settings.maximumBodies == 0u ||
                settings.maximumBodies > kHardMaximumBodies) {
                return { false, "NGIO provider result limits are out of range" };
            }
            if (settings.ignoredGrass.size() > kHardMaximumSettingsEntries ||
                settings.ignoredBases.size() > kHardMaximumSettingsEntries ||
                settings.ignoredTextures.size() > kHardMaximumSettingsEntries ||
                settings.cliffBases.size() > kHardMaximumSettingsEntries ||
                settings.visualRules.size() > kHardMaximumSettingsEntries) {
                return { false, "NGIO settings collection exceeds the hard cap" };
            }
            if (!settings.rayCastEnabled && settings.cliffsEnabled) {
                return { false,
                    "ray-disabled plus cliffs-enabled is unsupported because the pinned source leaves hitCliff uninitialized" };
            }
            if (needsRaySemantics &&
                (settings.endpointPolicy == NgioEndpointPolicy::unknown ||
                    settings.backfacePolicy == NgioBackfacePolicy::unknown)) {
                return { false,
                    "ray endpoint/backface semantics are unresolved; use an explicit normalized provider policy" };
            }
            for (const auto& key : settings.ignoredGrass) {
                if (!IsValidFormKey(key)) {
                    return { false, "NGIO ignored GRAS key is malformed" };
                }
            }
            for (const auto& key : settings.ignoredBases) {
                if (!IsValidFormKey(key)) {
                    return { false, "NGIO ignored base key is malformed" };
                }
            }
            for (const auto& key : settings.ignoredTextures) {
                if (!IsValidFormKey(key)) {
                    return { false, "NGIO ignored texture key is malformed" };
                }
            }
            for (const auto& key : settings.cliffBases) {
                if (!IsValidFormKey(key)) {
                    return { false, "NGIO cliff base key is malformed" };
                }
            }
            for (const auto& rule : settings.visualRules) {
                if (!IsValidFormKey(rule.base)) {
                    return { false, "NGIO visual rule base key is malformed" };
                }
                for (const auto name : rule.ordinaryIgnoredNames) {
                    if (name.empty()) {
                        return { false, "NGIO ordinary visual rule has an empty name" };
                    }
                }
                for (const auto name : rule.cliffAllowedNames) {
                    if (name.empty()) {
                        return { false, "NGIO cliff allowed rule has an empty name" };
                    }
                }
                for (const auto name : rule.cliffBlockedNames) {
                    if (name.empty()) {
                        return { false, "NGIO cliff blocked rule has an empty name" };
                    }
                }
            }
            if (settings.cliffsEnabled &&
                settings.cliffWaterPolicy == NgioCliffWaterPolicy::unknown) {
                return { false,
                    "cliff water-mode mapping is unknown; use the explicit project-water policy" };
            }
            return { true, {} };
        }

        [[nodiscard]] bool IsProjectBelowOnlyMode(
            std::uint32_t waterState) noexcept
        {
            return waterState == static_cast<std::uint32_t>(
                                      GrassRuntimeHeightMode::belowOnlyAtLeast) ||
                waterState == static_cast<std::uint32_t>(
                    GrassRuntimeHeightMode::belowOnlyAtMost);
        }

        struct BatchView
        {
            bool noHit{};
            bool pairOnly{};
            std::span<const NgioRawHit> hits;
            std::span<const NgioBodyMetadata> bodies;
        };

        struct BatchValidation
        {
            bool valid{};
            GrassSceneQueryResult failure{};
            BatchView batch{};
        };

        [[nodiscard]] bool HasBody(
            std::span<const NgioBodyMetadata> bodies,
            std::uint64_t bodyId) noexcept
        {
            const auto it = std::lower_bound(bodies.begin(), bodies.end(), bodyId,
                [](const NgioBodyMetadata& body, std::uint64_t id) {
                    return body.bodyId < id;
                });
            return it != bodies.end() && it->bodyId == bodyId;
        }

        [[nodiscard]] const NgioBodyMetadata* FindBody(
            std::span<const NgioBodyMetadata> bodies,
            std::uint64_t bodyId) noexcept
        {
            const auto it = std::lower_bound(bodies.begin(), bodies.end(), bodyId,
                [](const NgioBodyMetadata& body, std::uint64_t id) {
                    return body.bodyId < id;
                });
            if (it != bodies.end() && it->bodyId == bodyId) {
                return &*it;
            }
            return nullptr;
        }

        [[nodiscard]] BatchValidation ValidateBatch(
            NgioHitBatchResult result,
            const GrassSceneCellIdentity& expected,
            std::size_t maximumHits,
            std::size_t maximumBodies,
            std::string_view operation,
            bool phantom)
        {
            if (!IsValidProviderStatus(result.status)) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              std::string(operation) +
                                  " returned an invalid provider status"),
                    {} };
            }
            if (result.status != NgioProviderStatus::ready &&
                result.status != NgioProviderStatus::noHit) {
                return { false, ProviderFailure(result.status,
                              ProviderError(operation, std::move(result.error))),
                    {} };
            }
            if (result.reportedIdentity == nullptr ||
                *result.reportedIdentity != expected) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              std::string(operation) +
                                  " reported an unknown or mismatched scene identity"),
                    {} };
            }
            if (result.hits.size() > maximumHits ||
                result.bodies.size() > maximumBodies) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              std::string(operation) +
                                  " exceeded the configured provider result cap"),
                    {} };
            }
            if (result.status == NgioProviderStatus::noHit) {
                if (!result.hits.empty() || !result.bodies.empty()) {
                    return { false, Failure(GrassSceneQueryStatus::unsupported,
                                  std::string(operation) +
                                      " marked a nonempty result as no-hit"),
                        {} };
                }
                return { true, {}, { true, false, {}, {} } };
            }
            if (result.hits.empty() || result.bodies.empty()) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              std::string(operation) +
                                  " returned ready without hits and metadata"),
                    {} };
            }
            std::uint64_t previousBodyId = 0u;
            for (const auto& body : result.bodies) {
                // An absent reference is allowed; a present malformed
                // reference is not.  Base has the same rule below.
                if (body.bodyId == 0u || body.bodyId <= previousBodyId ||
                    body.collisionLayer >= 64u ||
                    (body.reference && !IsValidFormKey(*body.reference))) {
                    return { false, Failure(GrassSceneQueryStatus::unsupported,
                                  std::string(operation) +
                                      " returned malformed body metadata"),
                        {} };
                }
                if (body.base && !IsValidFormKey(*body.base)) {
                    return { false, Failure(GrassSceneQueryStatus::unsupported,
                                  std::string(operation) +
                                      " returned a malformed base form"),
                        {} };
                }
                previousBodyId = body.bodyId;
            }
            std::uint64_t previousOrder = 0u;
            bool first = true;
            bool pairOnly = false;
            for (const auto& hit : result.hits) {
                if (hit.bodyId == 0u || !HasBody(result.bodies, hit.bodyId) ||
                    (!first && hit.collectorOrder <= previousOrder) ||
                    (phantom && hit.geometryKind !=
                        NgioHitGeometryKind::phantomBodyPair) ||
                    (!phantom && hit.geometryKind !=
                        NgioHitGeometryKind::rayContact) ||
                    (!phantom && (!IsFinite(hit.fraction) ||
                        hit.fraction < 0.0F || hit.fraction > 1.0F ||
                        !IsFinite(hit.position) || !IsFinite(hit.normal)))) {
                    return { false, Failure(GrassSceneQueryStatus::unsupported,
                                  std::string(operation) +
                                      " returned malformed hit identity or geometry"),
                        {} };
                }
                previousOrder = hit.collectorOrder;
                first = false;
                pairOnly = hit.geometryKind ==
                    NgioHitGeometryKind::phantomBodyPair;
            }
            return { true, {}, { false, pairOnly, result.hits, result.bodies } };
        }

        struct Reduction
        {
            bool hasHit{};
            bool anyCliff{};
            bool missingBase{};
            std::size_t selected{};
            std::size_t highest{};
        };

        struct ReductionResult
        {
            bool valid{};
            GrassSceneQueryResult failure{};
            Reduction reduction{};
        };

        [[nodiscard]] ReductionResult Reduce(
            const NgioCollisionSettings& settings,
            const BatchView& batch,
            bool ignoreCliffs,
            bool supportMode,
            bool selectFirst,
            bool pairOnly)
        {
            Reduction result{};
            double selectedFraction = 0.0;
            double highestZ = 0.0;
            const bool baseRequired = !settings.ignoredBases.empty() ||
                (!settings.cliffBases.empty() && !ignoreCliffs);
            if (!settings.collisionLayerMask) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              "NGIO collision layer mask is unresolved"), {} };
            }
            for (std::size_t i = 0u; i < batch.hits.size(); ++i) {
                const auto& hit = batch.hits[i];
                const auto* body = FindBody(batch.bodies, hit.bodyId);
                if (body == nullptr) {
                    return { false, Failure(GrassSceneQueryStatus::unsupported,
                                  "scene provider omitted hit body metadata"),
                        {} };
                }
                if ((*settings.collisionLayerMask &
                        (std::uint64_t{ 1u } << body->collisionLayer)) == 0u) {
                    continue;
                }
                if (!body->base && baseRequired) {
                    if (supportMode) {
                        // Support rays use this as a normal source-level
                        // support failure; the caller will run false-cliff
                        // rechecking.  Other decisions fail closed.
                        result.missingBase = true;
                        continue;
                    }
                    return { false, Failure(GrassSceneQueryStatus::unsupported,
                                  "scene provider omitted required hit base form"),
                        {} };
                }
                if (body->base && Contains(settings.ignoredBases, *body->base)) {
                    continue;
                }
                const bool isCliff = body->base &&
                    Contains(settings.cliffBases, *body->base);
                if (ignoreCliffs && isCliff) {
                    continue;
                }
                if (!result.hasHit ||
                    (!selectFirst && !pairOnly &&
                        static_cast<double>(hit.fraction) < selectedFraction)) {
                    if (!pairOnly) {
                        selectedFraction = static_cast<double>(hit.fraction);
                    }
                    result.selected = i;
                }
                if (!result.hasHit || pairOnly ||
                    static_cast<double>(hit.position[2]) > highestZ) {
                    if (!pairOnly) {
                        highestZ = static_cast<double>(hit.position[2]);
                    }
                    result.highest = i;
                }
                result.hasHit = true;
                result.anyCliff = result.anyCliff || isCliff;
            }
            return { true, {}, result };
        }

        struct SceneQueryResult
        {
            bool valid{};
            GrassSceneQueryResult failure{};
            Reduction reduction{};
            BatchView batch{};
        };

        [[nodiscard]] SceneQueryResult RunCast(
            const NgioCollisionSceneProvider& provider,
            const GrassSceneCellIdentity& scene,
            const NgioCollisionSettings& settings,
            const NgioCastRequest& request,
            bool phantom,
            bool ignoreCliffs,
            bool supportMode,
            bool selectFirst)
        {
            const auto availability = provider.CheckScene(scene);
            if (availability.status != NgioProviderStatus::ready) {
                return { false, ProviderFailure(availability.status,
                              ProviderError("scene availability", availability.error)),
                    {}, {} };
            }
            if (availability.reportedIdentity == nullptr ||
                *availability.reportedIdentity != scene) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              "scene provider returned a mismatched scene identity"),
                    {}, {} };
            }
            const auto query = phantom ? provider.QueryPhantom(scene, request) :
                                         provider.QueryRay(scene, request);
            const auto batch = ValidateBatch(query, scene, settings.maximumHits,
                settings.maximumBodies, phantom ? "phantom query" : "ray query",
                phantom);
            if (!batch.valid) {
                return { false, batch.failure, {}, {} };
            }
            if (batch.batch.noHit) {
                return { true, {}, {}, batch.batch };
            }
            const auto reduction = Reduce(settings, batch.batch, ignoreCliffs,
                supportMode, selectFirst, batch.batch.pairOnly);
            if (!reduction.valid) {
                return { false, reduction.failure, {}, batch.batch };
            }
            return { true, {}, reduction.reduction, batch.batch };
        }

        struct BoundsWidths
        {
            std::array<float, 2> values{ kDefaultHalfSpan, kDefaultHalfSpan };
            // RaycastHelper.cpp:812-815 uses integer span division for
            // support offsets. Keep that representation separate from the
            // floating phantom dimensions above.
            std::array<int, 2> supportValues{ 20, 20 };
            bool useful{};
            bool unsupported{};
        };

        [[nodiscard]] BoundsWidths UsefulWidths(
            const std::optional<GrassObjectBounds>& bounds) noexcept
        {
            if (!bounds) {
                return {};
            }
            // RaycastHelper.cpp:323-329 and 798-807 tests only the two X
            // endpoints. It does not ask whether the X/Y spans are positive.
            // A branch with an unusable span cannot be represented safely by
            // this normalized provider, so it is explicit fail-closed rather
            // than a guessed fallback.
            if (bounds->maximum[0] == 0 || bounds->minimum[0] == 0) {
                return {};
            }
            const auto spanX = std::abs(static_cast<int>(bounds->maximum[0]) -
                static_cast<int>(bounds->minimum[0]));
            const auto spanY = std::abs(static_cast<int>(bounds->maximum[1]) -
                static_cast<int>(bounds->minimum[1]));
            if (spanX == 0 || spanY == 0) {
                return { {}, {}, false, true };
            }
            return { {
                static_cast<float>(spanX) * 0.5F,
                static_cast<float>(spanY) * 0.5F },
                { spanX / 2, spanY / 2 }, true, false };
        }

        [[nodiscard]] bool BuildCast(
            const NgioCollisionSettings& settings,
            const GrassSceneCandidate& candidate,
            NgioCastRequest& request,
            std::string& error) noexcept
        {
            const float z = candidate.terrainPosition[2];
            request.start = candidate.terrainPosition;
            request.end = candidate.terrainPosition;
            request.start[2] = z - settings.rayDepth;
            request.end[2] = z + settings.rayHeight;
            request.verticalSpan = settings.rayDepth + settings.rayHeight;
            if (!IsFinite(request.start) || !IsFinite(request.end)) {
                error = "NGIO cast span overflowed float coordinates";
                return false;
            }
            if (!IsFinite(request.verticalSpan) || request.verticalSpan <= 0.0F) {
                error = "NGIO cast vertical span is not finite or positive";
                return false;
            }
            switch (settings.rayCastMode) {
            case NgioRayCastMode::legacyRay:
                request.shape = NgioCastShape::ray;
                return true;
            case NgioRayCastMode::capsule:
            case NgioRayCastMode::box:
                break;
            case NgioRayCastMode::unknown:
                error = "NGIO ray-cast mode is unresolved";
                return false;
            }
            const auto widths = UsefulWidths(candidate.objectBounds);
            if (widths.unsupported) {
                error = "NGIO useful bounds selected by source contain a zero span";
                return false;
            }
            float halfX = widths.values[0];
            float halfY = widths.values[1];
            if (settings.widthOverride) {
                halfX = *settings.widthOverride * 0.5F;
                halfY = halfX;
            }
            if (!IsFinite(halfX) || !IsFinite(halfY) || halfX <= 0.0F ||
                halfY <= 0.0F) {
                error = "NGIO cast dimensions are not finite or positive";
                return false;
            }
            if (settings.rayCastMode == NgioRayCastMode::capsule) {
                request.shape = NgioCastShape::capsule;
                if (!settings.widthMultiplier) {
                    error = "NGIO capsule width multiplier is unresolved";
                    return false;
                }
                // The source fallback starts at radius 20. The extra half is
                // only applied after useful bounds set radius=max(width)*.5.
                const float radius = widths.useful ?
                    (std::max)(halfX, halfY) * 0.5F : halfX;
                request.capsuleRadius = settings.widthOverride ? halfX :
                    radius * *settings.widthMultiplier;
                request.halfExtents = { request.capsuleRadius,
                    request.capsuleRadius, request.verticalSpan * 0.5F };
            } else {
                request.shape = NgioCastShape::box;
                request.halfExtents = { halfX, halfY,
                    request.verticalSpan * 0.5F };
            }
            if (!IsFinite(request.capsuleRadius) ||
                !IsFinite(request.halfExtents)) {
                error = "NGIO cast dimensions overflowed";
                return false;
            }
            return true;
        }

        [[nodiscard]] bool BuildSupportCast(
            const std::array<float, 3>& point,
            float baseZ,
            float tolerance,
            NgioCastRequest& request,
            std::string& error) noexcept
        {
            request = {};
            request.shape = NgioCastShape::ray;
            request.start = point;
            request.end = point;
            request.start[2] = baseZ - tolerance;
            request.end[2] = baseZ + tolerance;
            request.verticalSpan = tolerance * 2.0F;
            if (!IsFinite(request.start) || !IsFinite(request.end) ||
                !IsFinite(request.verticalSpan)) {
                error = "NGIO support cast span overflowed float coordinates";
                return false;
            }
            return true;
        }

        struct OrdinaryResult
        {
            bool valid{};
            GrassSceneQueryResult failure{};
            bool hasHit{};
            bool anyCliff{};
        };

        [[nodiscard]] OrdinaryResult RunOrdinary(
            const NgioCollisionSceneProvider& provider,
            const GrassSceneCellIdentity& owner,
            const GrassSceneCellIdentity& active,
            const NgioCollisionSettings& settings,
            const GrassSceneCandidate& candidate,
            bool ignoreCliffs)
        {
            NgioCastRequest request{};
            std::string error;
            if (!BuildCast(settings, candidate, request, error)) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              std::move(error)), false, false };
            }
            const bool phantom = request.shape != NgioCastShape::ray;
            const auto& scene = phantom ? owner : active;
            const auto cast = RunCast(provider, scene, settings, request, phantom,
                ignoreCliffs, false, phantom);
            if (!cast.valid) {
                return { false, cast.failure, false, false };
            }
            if (!cast.reduction.hasHit) {
                return { true, {}, false, false };
            }
            const auto* selectedBody = FindBody(cast.batch.bodies,
                cast.batch.hits[cast.reduction.selected].bodyId);
            if (selectedBody == nullptr) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              "ordinary reduction selected an unknown body"),
                    false, false };
            }
            const bool baseRequired = !settings.ignoredBases.empty() ||
                (!settings.cliffBases.empty() && !ignoreCliffs) ||
                !settings.visualRules.empty();
            if (!selectedBody->base && baseRequired) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              "ordinary decision omitted its required base form"),
                    false, false };
            }
            const auto* rule = selectedBody->base ?
                FindVisualRule(settings.visualRules, *selectedBody->base) : nullptr;
            if (rule != nullptr && !rule->ordinaryIgnoredNames.empty()) {
                const auto point = phantom ? candidate.terrainPosition :
                    cast.batch.hits[cast.reduction.highest].position;
                const auto visual = provider.ClassifyNearestVisualShape(
                    scene, selectedBody->bodyId, point);
                for (const auto configured : rule->ordinaryIgnoredNames) {
                    const auto match = MatchVisualResult(visual, configured,
                        "ordinary visual-shape classification");
                    if (!match.valid) {
                        return { false, match.failure, false, false };
                    }
                    if (match.matched) {
                        // Source accepts the whole cast when the selected
                        // body's configured rendered shape is ignored.
                        // In the phantom path hitCliff was assigned before
                        // this early return. The legacy ray path returns
                        // before that assignment, leaving the hook byte
                        // undefined; do not invent a deterministic outcome.
                        if (!phantom) {
                            return { false, Failure(GrassSceneQueryStatus::unsupported,
                                          "legacy ray visual exception has source-undefined hitCliff control flow"),
                                false, false };
                        }
                        return { true, {}, false, cast.reduction.anyCliff };
                    }
                }
            }
            return { true, {}, true, cast.reduction.anyCliff };
        }

        [[nodiscard]] GrassSceneQueryResult SampleTextures(
            const NgioCollisionSceneProvider& provider,
            const GrassSceneCellIdentity& owner,
            const NgioCollisionSettings& settings,
            const GrassSceneCandidate& candidate)
        {
            if (settings.ignoredTextures.empty()) {
                return Accepted();
            }
            const auto sample = [&](const std::array<float, 3>& point)
                -> GrassSceneQueryResult {
                const auto result = provider.SampleLandscapeTexture(owner, point);
                if (result.reportedIdentity == nullptr ||
                    *result.reportedIdentity != owner) {
                    return Failure(GrassSceneQueryStatus::unsupported,
                        "landscape texture provider returned a mismatched scene identity");
                }
                if (result.status == NgioProviderStatus::noHit) {
                    if (result.texture) {
                        return Failure(GrassSceneQueryStatus::unsupported,
                            "landscape texture no-hit included unexpected texture metadata");
                    }
                    return Accepted();
                }
                if (result.status != NgioProviderStatus::ready) {
                    return ProviderFailure(result.status,
                        ProviderError("landscape texture sample", result.error));
                }
                if (!result.texture) {
                    return Failure(GrassSceneQueryStatus::unsupported,
                        "landscape texture provider omitted required texture metadata");
                }
                if (!IsValidFormKey(*result.texture)) {
                    return Failure(GrassSceneQueryStatus::unsupported,
                        "landscape texture provider returned a malformed texture key");
                }
                if (Contains(settings.ignoredTextures, *result.texture)) {
                    return Failure(GrassSceneQueryStatus::rejected,
                        "candidate uses an ignored landscape texture");
                }
                return Accepted();
            };
            auto result = sample(candidate.terrainPosition);
            if (result.status != GrassSceneQueryStatus::accepted) {
                return result;
            }
            if (settings.textureWidth <= 0.0F) {
                return result;
            }
            const float width = settings.textureWidth;
            const std::array<std::array<float, 3>, 4> offsets{
                std::array<float, 3>{ width, 0.0F, 0.0F },
                std::array<float, 3>{ -width, 0.0F, 0.0F },
                std::array<float, 3>{ 0.0F, width, 0.0F },
                std::array<float, 3>{ 0.0F, -width, 0.0F } };
            for (const auto& offset : offsets) {
                auto point = candidate.terrainPosition;
                point[0] += offset[0];
                point[1] += offset[1];
                if (!IsFinite(point)) {
                    return Failure(GrassSceneQueryStatus::unsupported,
                        "landscape texture sample position overflowed");
                }
                result = sample(point);
                if (result.status != GrassSceneQueryStatus::accepted) {
                    return result;
                }
            }
            return result;
        }

        struct RelocationAttempt
        {
            bool valid{};
            GrassSceneQueryResult failure{};
            bool changed{};
            float height{};
            std::array<float, 3> normal{};
            bool forceFit{};
        };

        [[nodiscard]] RelocationAttempt TryRelocate(
            const NgioCollisionSceneProvider& provider,
            const GrassSceneCellIdentity& active,
            const NgioCollisionSettings& settings,
            const GrassSceneCandidate& candidate)
        {
            if (settings.cliffWaterPolicy == NgioCliffWaterPolicy::unknown) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              "cliff water-mode semantics are unknown"), false, {}, {}, false };
            }
            if (settings.cliffWaterPolicy == NgioCliffWaterPolicy::projectBelowOnlyModes &&
                IsProjectBelowOnlyMode(candidate.waterState)) {
                return { true, {}, false, candidate.terrainPosition[2], {}, false };
            }
            const auto availability = provider.CheckScene(active);
            if (availability.status != NgioProviderStatus::ready) {
                return { false, ProviderFailure(availability.status,
                              ProviderError("active cliff scene availability", availability.error)),
                    false, {}, {}, false };
            }
            if (availability.reportedIdentity == nullptr ||
                *availability.reportedIdentity != active) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              "active cliff scene identity mismatched the bound identity"),
                    false, {}, {}, false };
            }
            NgioCastRequest upward{};
            upward.shape = NgioCastShape::ray;
            upward.start = candidate.terrainPosition;
            upward.end = candidate.terrainPosition;
            upward.end[2] += kCliffRayHeight;
            upward.verticalSpan = kCliffRayHeight;
            if (!IsFinite(upward.end) || !IsFinite(upward.verticalSpan)) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              "upward cliff ray overflowed"), false, {}, {}, false };
            }
            const auto raw = provider.QueryRay(active, upward);
            const auto batch = ValidateBatch(raw, active, settings.maximumHits,
                settings.maximumBodies, "upward cliff ray", false);
            if (!batch.valid) {
                return { false, batch.failure, false, {}, {}, false };
            }
            if (batch.batch.noHit) {
                return { true, {}, false, candidate.terrainPosition[2], {}, false };
            }
            const auto reduction = Reduce(settings, batch.batch, false, true, false,
                false);
            if (!reduction.valid) {
                return { false, reduction.failure, false, {}, {}, false };
            }
            if (reduction.reduction.missingBase) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              "upward cliff ray omitted required hit base form"),
                    false, {}, {}, false };
            }
            if (!reduction.reduction.hasHit) {
                return { true, {}, false, candidate.terrainPosition[2], {}, false };
            }
            const auto* selectedBody = FindBody(batch.batch.bodies,
                batch.batch.hits[reduction.reduction.selected].bodyId);
            if (selectedBody == nullptr || !selectedBody->base) {
                return { true, {}, false, candidate.terrainPosition[2], {}, false };
            }
            if (!Contains(settings.cliffBases, *selectedBody->base)) {
                return { true, {}, false, candidate.terrainPosition[2], {}, false };
            }
            std::size_t cliffIndex = batch.batch.hits.size();
            float cliffZ = candidate.terrainPosition[2];
            std::array<float, 3> cliffNormal{};
            for (std::size_t i = 0u; i < batch.batch.hits.size(); ++i) {
                const auto& hit = batch.batch.hits[i];
                const auto* body = FindBody(batch.batch.bodies, hit.bodyId);
                if (body == nullptr || !body->base ||
                    !settings.collisionLayerMask ||
                    (*settings.collisionLayerMask &
                        (std::uint64_t{ 1u } << body->collisionLayer)) == 0u ||
                    Contains(settings.ignoredBases, *body->base) ||
                    !Contains(settings.cliffBases, *body->base) ||
                    hit.fraction >= 1.0F || hit.position[2] <= cliffZ) {
                    continue;
                }
                if (cliffIndex == batch.batch.hits.size() ||
                    hit.position[2] > cliffZ) {
                    cliffNormal = { -hit.normal[0], -hit.normal[1], -hit.normal[2] };
                    if (!IsUnitNormal(cliffNormal)) {
                        return { false, Failure(GrassSceneQueryStatus::unsupported,
                                      "higher cliff hit normal is not finite unit geometry"),
                            false, {}, {}, false };
                    }
                    if (!IsFinite(cliffNormal[2]) || cliffNormal[2] < -1.0F ||
                        cliffNormal[2] > 1.0F) {
                        return { false, Failure(GrassSceneQueryStatus::unsupported,
                                      "higher cliff hit normal is outside acos domain"),
                            false, {}, {}, false };
                    }
                    const float angleRadians = std::acos(cliffNormal[2]);
                    if (!IsFinite(angleRadians) ||
                        angleRadians < DegreesToRadians(candidate.minimumSlopeDegrees) ||
                        angleRadians > DegreesToRadians(candidate.maximumSlopeDegrees)) {
                        return { true, {}, false, candidate.terrainPosition[2], {}, false };
                    }
                    cliffIndex = i;
                    cliffZ = hit.position[2];
                }
            }
            if (cliffIndex == batch.batch.hits.size()) {
                return { true, {}, false, candidate.terrainPosition[2], {}, false };
            }
            const auto& cliffHit = batch.batch.hits[cliffIndex];
            // NGIO selects the rule/object from the strict minimum-fraction
            // hit, but asks the rendered-shape helper at the independent
            // highest configured-cliff position.
            const auto* rule = FindVisualRule(settings.visualRules,
                *selectedBody->base);
            if (rule != nullptr && HasRequiredVisualClassification(*rule) &&
                (!rule->cliffAllowedNames.empty() ||
                    !rule->cliffBlockedNames.empty())) {
            const auto visual = provider.ClassifyNearestVisualShape(
                    active, selectedBody->bodyId, cliffHit.position);
                // The source guards both allowed and blocked checks on a
                // closest rendered object. A ready absent-object result is a
                // legitimate pass-through, while malformed/unsupported
                // provider evidence still fails closed.
                const auto visualEvidence = MatchVisualResult(visual, {},
                    "cliff visual-shape classification");
                if (!visualEvidence.valid) {
                    return { false, visualEvidence.failure, false, {}, {}, false };
                }
                if (visual.nearestShapePresent && !rule->cliffAllowedNames.empty()) {
                    for (const auto allowed : rule->cliffAllowedNames) {
                        const auto match = MatchVisualResult(visual, allowed,
                            "cliff visual-shape classification");
                        if (!match.valid) {
                            return { false, match.failure, false, {}, {}, false };
                        }
                        if (!match.matched) {
                            return { true, {}, false,
                                candidate.terrainPosition[2], {}, false };
                        }
                    }
                }
                for (const auto blocked : rule->cliffBlockedNames) {
                    if (!visual.nearestShapePresent) {
                        break;
                    }
                    const auto match = MatchVisualResult(visual, blocked,
                        "cliff visual-shape classification");
                    if (!match.valid) {
                        return { false, match.failure, false, {}, {}, false };
                    }
                    if (match.matched) {
                        return { true, {}, false,
                            candidate.terrainPosition[2], {}, false };
                    }
                }
            }
            const float tolerance = rule != nullptr && rule->steep ? 80.0F : 30.0F;
            const float relocatedZ = cliffHit.position[2];
            if (!IsFinite(relocatedZ)) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              "cliff relocation produced non-finite geometry"),
                    false, {}, {}, false };
            }
            const auto relocatedNormal = cliffNormal;
            const auto widths = UsefulWidths(candidate.objectBounds);
            if (widths.unsupported) {
                return { false, Failure(GrassSceneQueryStatus::unsupported,
                              "NGIO support bounds selected by source contain a zero span"),
                    false, {}, {}, false };
            }
            const float supportWidth = widths.useful ? static_cast<float>(
                (std::max)(widths.supportValues[0], widths.supportValues[1]) + 40) :
                80.0F;
            const float offsetX = supportWidth;
            const float offsetY = supportWidth;
            const std::array<std::array<float, 2>, 4> offsets{
                std::array<float, 2>{ offsetX, 0.0F },
                std::array<float, 2>{ -offsetX, 0.0F },
                std::array<float, 2>{ 0.0F, offsetY },
                std::array<float, 2>{ 0.0F, -offsetY } };
            // The source mutates this flag before support validation.  Keep it
            // in the result even when a later support ray fails.
            for (const auto& offset : offsets) {
                auto point = candidate.terrainPosition;
                point[0] += offset[0];
                point[1] += offset[1];
                if (!IsFinite(point)) {
                    return { true, {}, false, candidate.terrainPosition[2], {}, true };
                }
                NgioCastRequest support{};
                std::string error;
                if (!BuildSupportCast(point, relocatedZ, tolerance, support, error)) {
                    return { true, {}, false, candidate.terrainPosition[2], {}, true };
                }
                const auto cast = RunCast(provider, active, settings, support, false,
                    false, true, false);
                if (!cast.valid) {
                    if (cast.failure.status == GrassSceneQueryStatus::unsupported ||
                        cast.failure.status == GrassSceneQueryStatus::queryError) {
                        return { false, cast.failure, false, {}, {}, true };
                    }
                    return { true, {}, false, candidate.terrainPosition[2], {}, true };
                }
                if (!cast.reduction.hasHit) {
                    return { true, {}, false, candidate.terrainPosition[2], {}, true };
                }
                if (cast.reduction.missingBase) {
                    return { true, {}, false, candidate.terrainPosition[2], {}, true };
                }
                const auto* supportBody = FindBody(cast.batch.bodies,
                    cast.batch.hits[cast.reduction.selected].bodyId);
                if (supportBody == nullptr || !supportBody->base) {
                    return { true, {}, false, candidate.terrainPosition[2], {}, true };
                }
                if (Contains(settings.cliffBases, *supportBody->base)) {
                    continue;
                }
                const float supportZ = cast.batch.hits[cast.reduction.highest].position[2];
                if (!IsFinite(supportZ) ||
                    std::abs(supportZ - relocatedZ) >
                        static_cast<float>(kSupportTolerance)) {
                    return { true, {}, false, candidate.terrainPosition[2], {}, true };
                }
            }
            return { true, {}, true, relocatedZ, relocatedNormal, true };
        }
    }

    NgioCollisionSettings NgioCollisionSettings::WithProjectWaterModes() noexcept
    {
        NgioCollisionSettings settings{};
        settings.cliffWaterPolicy = NgioCliffWaterPolicy::projectBelowOnlyModes;
        return settings;
    }

    NgioCollisionSettings
        NgioCollisionSettings::WithNormalizedProviderPolicies() noexcept
    {
        auto settings = WithProjectWaterModes();
        settings.endpointPolicy = NgioEndpointPolicy::inclusiveNormalized;
        settings.backfacePolicy = NgioBackfacePolicy::providerResolved;
        return settings;
    }

    NgioCollisionSceneQuery::NgioCollisionSceneQuery(
        GrassSceneCellIdentity owner,
        GrassSceneCellIdentity active,
        const NgioCollisionSceneProvider* provider,
        NgioCollisionSettings settings) noexcept :
        owner_(std::move(owner)),
        active_(std::move(active)),
        provider_(provider)
    {
        if (!CanOwnSettings(settings)) {
            return;
        }
        try {
            settings_ = std::make_shared<OwnedSettings>(settings);
        } catch (...) {
            // Construction cannot report an error through this established
            // noexcept GrassSceneQuery seam. A null owned snapshot makes
            // every later evaluation explicitly unsupported.
            settings_.reset();
        }
    }

    const GrassSceneCellIdentity& NgioCollisionSceneQuery::CellIdentity()
        const noexcept
    {
        return owner_;
    }

    GrassSceneQueryResult NgioCollisionSceneQuery::Evaluate(
        const GrassSceneCandidate& candidate) const
    {
        if (!settings_) {
            return Failure(GrassSceneQueryStatus::unsupported,
                "NGIO settings snapshot could not be owned safely");
        }
        const auto& configured = static_cast<const NgioCollisionSettings&>(*settings_);
        const auto settings = ValidateSettings(configured);
        if (!settings.valid) {
            return Failure(GrassSceneQueryStatus::unsupported, settings.error);
        }
        if (candidate.grass == nullptr || !IsValidFormKey(*candidate.grass) ||
            !IsFinite(candidate.terrainPosition) ||
            !IsFinite(candidate.terrainNormal) ||
            candidate.minimumSlopeDegrees > candidate.maximumSlopeDegrees ||
            candidate.minimumSlopeDegrees > 90u ||
            candidate.maximumSlopeDegrees > 90u ||
            candidate.waterState > 7u) {
            return Failure(GrassSceneQueryStatus::unsupported,
                "NGIO grass candidate is malformed or non-finite");
        }
        if (Contains(configured.ignoredGrass, *candidate.grass)) {
            return Accepted();
        }
        if (candidate.objectBounds &&
            (candidate.objectBounds->maximum[0] < candidate.objectBounds->minimum[0] ||
                candidate.objectBounds->maximum[1] < candidate.objectBounds->minimum[1] ||
                candidate.objectBounds->maximum[2] < candidate.objectBounds->minimum[2])) {
            return Failure(GrassSceneQueryStatus::unsupported,
                "NGIO grass object bounds are inverted");
        }
        if (!configured.rayCastEnabled && !configured.cliffsEnabled) {
            return Accepted();
        }
        if (provider_ == nullptr) {
            return Failure(GrassSceneQueryStatus::unsupported,
                "NGIO scene provider is absent");
        }
        if (!IsValidIdentity(owner_) || !IsValidIdentity(active_)) {
            return Failure(GrassSceneQueryStatus::unsupported,
                "NGIO owner or active scene identity is malformed");
        }
        if (configured.rayCastEnabled) {
            const auto texture = SampleTextures(*provider_, owner_, configured, candidate);
            if (texture.status != GrassSceneQueryStatus::accepted) {
                return texture;
            }
            const auto ordinary = RunOrdinary(*provider_, owner_, active_, configured,
                candidate, false);
            if (!ordinary.valid) {
                return ordinary.failure;
            }
            if (!ordinary.hasHit && (!configured.cliffsEnabled || !ordinary.anyCliff)) {
                return Accepted();
            }
            if (!configured.cliffsEnabled || !ordinary.anyCliff) {
                return Failure(GrassSceneQueryStatus::rejected,
                    "ordinary collision retained a body");
            }
            const auto relocation = TryRelocate(*provider_, active_, configured, candidate);
            if (!relocation.valid) {
                return relocation.failure;
            }
            if (relocation.changed && relocation.height != candidate.terrainPosition[2]) {
                return Relocated(relocation.height, relocation.normal,
                    relocation.forceFit);
            }
            const auto recheck = RunOrdinary(*provider_, owner_, active_, configured,
                candidate, true);
            if (!recheck.valid) {
                auto failure = recheck.failure;
                failure.forceFitToSlope = relocation.forceFit;
                return failure;
            }
            if (!recheck.hasHit) {
                return Accepted(relocation.forceFit);
            }
            auto rejected = Failure(GrassSceneQueryStatus::rejected,
                "false-cliff recheck retained a non-cliff body");
            rejected.forceFitToSlope = relocation.forceFit;
            return rejected;
        }
        // ray-disabled plus cliffs-enabled is rejected by settings validation;
        // with both features disabled this seam is an explicit no-op.
        return Accepted();
    }
}
