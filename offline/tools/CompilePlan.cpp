#include "ogc/BaseLandCompiler.h"
#include "ogc/CompactPlacement.h"
#include "ogc/AssetSourceConfig.h"
#include "ogc/CollisionScenePreflight.h"
#include "ogc/CgidOutputRun.h"
#include "ogc/CompilePlanCli.h"
#include "ogc/LandscapeRecords.h"
#include "ogc/GrassCacheFilename.h"
#include "ogc/GrassGeometryCatalog.h"
#include "ogc/GrassRecords.h"
#include "ogc/GrassSettings.h"
#include "ogc/GrassPlacement.h"
#include "ogc/LandscapeGrass.h"
#include "ogc/LoadOrder.h"
#include "ogc/LogicalCgidAssembler.h"
#include "ogc/NgioTaskSchedule.h"
#include "ogc/NgioCollisionConfig.h"
#include "ogc/NgioCollisionSceneQuery.h"
#include "ogc/PluginScanner.h"
#include "ogc/PackedInstance.h"
#include "ogc/RecordReader.h"
#include "ogc/SceneRejectionReplay.h"
#include "ogc/NgioCollisionWorld.h"
#include "ogc/NgioFormList.h"
#include "ogc/WorldspaceRecords.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <exception>
#include <future>
#include <memory>
#include <thread>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    constexpr std::uint32_t kCell = 0x4C4C4543u;
    constexpr std::uint32_t kRecordPersistentFlag = 0x400u;
    constexpr std::uint32_t kGrass = 0x53415247u;
    constexpr std::uint32_t kLandscape = 0x444E414Cu;
    constexpr std::uint32_t kLandscapeTexture = 0x5845544Cu;
    constexpr std::uint32_t kWorldspace = 0x444C5257u;
    constexpr std::uint8_t kNoSoulCairnInitialization =
        std::numeric_limits<std::uint8_t>::max();
    constexpr std::size_t kMaxSoulCairnInitializationContexts = 4u;

    using Key = std::pair<std::string, std::uint32_t>;

    // Runs body(0..count-1) on up to `threads` workers (0 = one per hardware
    // thread). Each index is independent; callers write only to their own
    // slot. The first exception is rethrown after every worker has stopped.
    template <class Body>
    void ParallelFor(std::size_t count, std::uint32_t threads, Body&& body)
    {
        std::size_t workers = threads != 0 ?
            threads : std::max(1u, std::thread::hardware_concurrency());
        workers = std::min(workers, count);
        if (workers <= 1) {
            for (std::size_t index = 0; index < count; ++index) {
                body(index);
            }
            return;
        }
        std::atomic<std::size_t> next{ 0 };
        std::atomic<bool> stop{ false };
        std::exception_ptr failure;
        std::atomic_flag failureClaimed = ATOMIC_FLAG_INIT;
        {
            std::vector<std::jthread> pool;
            pool.reserve(workers);
            for (std::size_t worker = 0; worker < workers; ++worker) {
                pool.emplace_back([&] {
                    while (!stop.load(std::memory_order_relaxed)) {
                        const auto index =
                            next.fetch_add(1, std::memory_order_relaxed);
                        if (index >= count) {
                            return;
                        }
                        try {
                            body(index);
                        } catch (...) {
                            if (!failureClaimed.test_and_set()) {
                                failure = std::current_exception();
                            }
                            stop.store(true, std::memory_order_relaxed);
                            return;
                        }
                    }
                });
            }
        }
        if (failure) {
            std::rethrow_exception(failure);
        }
    }

    struct PluginInput
    {
        std::filesystem::path path;
        ogc::ScannedPluginSnapshot snapshot;
    };

    struct PlacementTypeSummary
    {
        ogc::FormKey key;
        std::uint32_t runtimeFormId{};
        std::array<std::uint64_t, ogc::kLandscapeQuadrantCount>
            quadrantInstances{};
        std::uint64_t packedDigest{ ogc::kPackedWordsFnv1a64Offset };
    };

    struct CellJob
    {
        ogc::FormKey worldspace;
        ogc::FormKey cell;
        ogc::FormKey landscape;
        std::size_t winningPluginIndex{};
        std::size_t winningRecordIndex{};
        std::uint8_t soulCairnInitializationIndex{
            kNoSoulCairnInitialization};
        // Set when the winning LAND has no height data and was initialized
        // like ID 18788 does, with this worldspace default land height.
        std::optional<float> missingHeightLandDefault;
        std::array<std::int32_t, 2> coordinates{};
        // Times NGIO's PrecacheGrass schedule makes the engine generate this
        // cell; each generation appends one CGID document.
        std::size_t ngioGenerations{ 1 };
        // The centre of the loaded square during the first generation
        // (--ngio-task-grid only).
        std::optional<std::array<std::int32_t, 2>> ngioLoadCenter;
        std::string worldspaceEditorId;
        std::optional<std::uint8_t> rawWorldspaceFlags;
        std::optional<std::uint16_t> cellFlags;
        std::optional<float> cellWaterLevel;
        std::optional<float> worldspaceDefaultWaterHeight;
        std::optional<std::uint32_t> rawWorldspaceParentFormId;
        std::optional<std::uint16_t> rawWorldspaceParentFlags;
        std::optional<ogc::FormKey> resolvedWorldspaceParent;
        ogc::WaterResolution waterResolution;
        std::optional<ogc::FormKey> waterSourceWorldspace;
        std::size_t layerCount{};
        bool hasHeights{};
        bool hasNormals{};
        bool hasColors{};
        std::size_t grassTextureLayers{};
        std::size_t grassTypes{};
        std::size_t grassLinks{};
        std::size_t unresolvedTextureLayers{};
        std::vector<ogc::FormKey> unresolvedTextureKeys;
        std::size_t effectiveTextureSlots{};
        std::size_t overwrittenBaseLayers{};
        std::size_t overwrittenAlphaLayers{};
        std::size_t grassAnchors{};
        std::size_t activeAnchorTextureSlots{};
        std::size_t inactiveAlphaAnchorTextureSlots{};
        std::size_t inactiveAlphaAnchorLinks{};
        std::size_t selectedAnchorGrassLinks{};
        std::size_t perTextureCappedAnchorLinks{};
        std::size_t totalCappedAnchorLinks{};
        std::string placementStatus{ "not-requested" };
        std::string placementError;
        std::size_t placementTypes{};
        std::size_t placementParameterBatches{};
        std::uint64_t placementCandidates{};
        std::uint64_t placementDensityPasses{};
        std::uint64_t placementWaterRejected{};
        std::uint64_t placementSlopeRejected{};
        std::uint64_t placementSceneQueries{};
        std::uint64_t placementSceneAcceptedUnchanged{};
        std::uint64_t placementSceneRejected{};
        std::uint64_t placementSceneRelocated{};
        std::uint64_t placementSceneUnsupported{};
        std::uint64_t placementSceneErrors{};
        std::uint64_t placementInstances{};
        std::uint64_t placementPayloadBytes{};
        std::vector<PlacementTypeSummary> placementTypeSummaries;
        // Placement computed outside the plan loop (in parallel). Kept for
        // assembly unless the job's placement inputs change afterwards.
        bool placementDeferred{};
        // Held compactly between the passes (ogc/CompactPlacement.h).
        std::shared_ptr<const ogc::CompactPlacement> placementResult;
        // The assembled file, kept for publication.
        std::shared_ptr<const ogc::CgidFile> assembledFile;
        std::string collisionRayPlacementStatus{ "not-requested" };
        std::string collisionRayPlacementError;
        bool collisionRayPlacementRan{};
        std::uint64_t collisionRayPlacementCandidates{};
        std::uint64_t collisionRayPlacementSceneQueries{};
        std::uint64_t collisionRayPlacementAcceptedUnchanged{};
        std::uint64_t collisionRayPlacementAcceptedInstances{};
        std::uint64_t collisionRayPlacementRejected{};
        std::uint64_t collisionRayPlacementRelocated{};
        std::uint64_t collisionRayPlacementUnsupported{};
        std::uint64_t collisionRayPlacementErrors{};
        std::optional<std::uint64_t>
            collisionRayPlacementBaselineAcceptedInstances;
        std::optional<std::int64_t> collisionRayPlacementInstanceDelta;
        ogc::EffectiveLandscapeGrassLinks effectiveGrassLinks;
        std::string assemblyStatus{ "not-requested" };
        std::string assemblyError;
        std::size_t assemblyTypes{};
        std::size_t assemblyDuplicateTypes{};
        std::size_t assemblySkippedAppendBatches{};
        std::uint64_t assemblySkippedAppendInstances{};
        std::size_t assemblyPatches{};
        std::uint64_t assemblyInstances{};
        std::size_t assemblyBytes{};
        std::size_t assemblyMeasuredBytes{};
        std::size_t assemblyEncodedBytes{};
        bool assemblyRan{};
        std::string assemblySha256;
        std::string assemblyValidationStatus{ "not-requested" };
        std::string assemblyRoundTripStatus{ "not-requested" };
        bool assemblyNativeEmptyPolicyEstablished{};
        std::string publicationStatus{ "not-requested" };
        std::string publicationError;
        std::string publishedPath;
        bool preflightIdentical{};
        std::string collisionSceneStatus{ "not-requested" };
        std::string collisionSceneReferenceStatus{ "not-attempted" };
        std::string collisionSceneError;
        std::size_t collisionSceneReferences{};
        std::size_t collisionSceneExcludedNonDirectReferences{};
        std::size_t collisionSceneDirectCandidates{};
        std::size_t collisionSceneNormalizedReferences{};
        std::size_t collisionSceneTriangles{};
        std::size_t collisionSceneBodies{};
        std::size_t collisionSceneRetainedBytes{};
        std::uint32_t collisionSceneUnresolvedBlockers{};
        bool collisionSceneNativeComplete{};
        bool collisionSceneProviderReady{};
        std::size_t collisionSceneProviderSceneCount{};
        std::size_t collisionSceneProviderQueryWorkspace{};
    };

    struct WorldspaceDefinition
    {
        ogc::WorldspaceRecord record;
        std::optional<ogc::FormKey> resolvedParent;
        ogc::SoulCairnSourceProvenance source;
    };

    struct CellDefinition
    {
        ogc::CellRecord record;
        ogc::SoulCairnSourceProvenance source;
    };

    struct WorldspaceSummary
    {
        ogc::FormKey key;
        std::string editorId;
        std::size_t cells{};
        std::array<std::int32_t, 2> minimum{};
        std::array<std::int32_t, 2> maximum{};
        bool initialized{};
        std::size_t grassCells{};
    };

    std::optional<ogc::SoulCairnRuntimeInitializationContext>
        BuildSoulCairnInitializationContext(
            const ogc::FormKey& landscapeKey,
            const ogc::LandscapeRecord& landscapeRecord,
            std::size_t landscapePluginIndex,
            std::size_t landscapeRecordIndex,
            std::string_view landscapeSourcePlugin,
            const ogc::FormKey& worldspaceKey,
            const WorldspaceDefinition& worldspace,
            const ogc::FormKey& cellKey,
            const CellDefinition& cell,
            const std::array<std::int32_t, 2>& coordinates,
            std::size_t layerCount)
    {
        ogc::SoulCairnRuntimeInitializationContext context{};
        context.landscapeKey = landscapeKey;
        context.worldspaceKey = worldspaceKey;
        context.cellKey = cellKey;
        context.rawLandscapeFormId = landscapeRecord.formId;
        context.rawWorldspaceFormId = worldspace.record.formId;
        context.rawCellFormId = cell.record.formId;
        context.landscapeFlags = landscapeRecord.flags;
        context.cellCoordinates = coordinates;
        context.layerCount = layerCount;
        context.landscapeSource = ogc::SoulCairnSourceProvenance{
            ogc::NormalizePluginName(landscapeSourcePlugin),
            landscapePluginIndex,
            landscapeRecordIndex,
        };
        context.worldspaceSource = worldspace.source;
        context.cellSource = cell.source;
        if (worldspace.record.landDefaults) {
            context.hasWorldspaceLandDefaults = true;
            context.worldspaceLandHeightBits = std::bit_cast<std::uint32_t>(
                worldspace.record.landDefaults->landHeight);
        }
        if (worldspace.record.parent) {
            context.hasWorldspaceParent = true;
            context.rawWorldspaceParentFormId =
                worldspace.record.parent->worldspaceFormId;
            context.worldspaceParentFlags =
                worldspace.record.parent->flags;
        }
        context.resolvedWorldspaceParent = worldspace.resolvedParent;
        if (!ogc::IsConfirmedSoulCairnRuntimeInitializationContext(context)) {
            return std::nullopt;
        }
        return context;
    }

    std::optional<std::uint8_t> StoreSoulCairnInitializationContext(
        std::vector<ogc::SoulCairnRuntimeInitializationContext>& contexts,
        const ogc::SoulCairnRuntimeInitializationContext& context)
    {
        if (contexts.size() >= kMaxSoulCairnInitializationContexts ||
            contexts.size() >=
                static_cast<std::size_t>(kNoSoulCairnInitialization)) {
            return std::nullopt;
        }
        contexts.push_back(context);
        return static_cast<std::uint8_t>(contexts.size() - 1u);
    }

    std::string JsonString(std::string_view value)
    {
        std::ostringstream output;
        output << '"';
        for (const unsigned char byte : value) {
            switch (byte) {
            case '"': output << "\\\""; break;
            case '\\': output << "\\\\"; break;
            case '\b': output << "\\b"; break;
            case '\f': output << "\\f"; break;
            case '\n': output << "\\n"; break;
            case '\r': output << "\\r"; break;
            case '\t': output << "\\t"; break;
            default:
                if (byte < 0x20u) {
                    output << "\\u" << std::hex << std::setw(4)
                           << std::setfill('0') << static_cast<unsigned>(byte)
                           << std::dec;
                } else {
                    output << static_cast<char>(byte);
                }
            }
        }
        output << '"';
        return output.str();
    }

    std::string Hex64(std::uint64_t value)
    {
        std::ostringstream output;
        output << std::hex << std::setw(16) << std::setfill('0') << value;
        return output.str();
    }

    std::string RuntimeCellHex(std::uint32_t value)
    {
        char text[16];
        std::snprintf(text, sizeof(text), "%08X", value);
        return text;
    }

    std::string FormKeyText(const ogc::FormKey& key)
    {
        std::ostringstream output;
        output << key.plugin << ':' << std::uppercase << std::hex
               << std::setw(6) << std::setfill('0') << key.localId;
        return output.str();
    }

    std::string JsonFloat(const std::optional<float>& value)
    {
        if (!value || !std::isfinite(*value)) {
            return "null";
        }
        std::ostringstream output;
        output << std::setprecision(std::numeric_limits<float>::max_digits10)
               << *value;
        return output.str();
    }

    template <class T>
    std::string JsonNumber(T value)
    {
        if constexpr (std::is_floating_point_v<T>) {
            std::ostringstream output;
            output << std::setprecision(
                std::numeric_limits<T>::max_digits10) << value;
            return output.str();
        } else {
            return std::to_string(value);
        }
    }

    template <class T>
    std::string JsonUnsigned(const std::optional<T>& value)
    {
        return value ? std::to_string(static_cast<std::uint64_t>(*value)) :
                       "null";
    }

    std::string JsonFormKey(const std::optional<ogc::FormKey>& value)
    {
        return value ? JsonString(FormKeyText(*value)) : "null";
    }

    std::string JsonFormKeyList(std::span<const ogc::FormKey> values)
    {
        std::string json = "[";
        for (std::size_t index = 0; index < values.size(); ++index) {
            if (index != 0) json += ',';
            json += JsonString(FormKeyText(values[index]));
        }
        json += ']';
        return json;
    }

    std::string JsonSigned(const std::optional<std::int64_t>& value)
    {
        return value ? std::to_string(*value) : "null";
    }

    std::string PlacementTypeSummariesJson(
        std::span<const PlacementTypeSummary> summaries)
    {
        std::string json = "[";
        for (std::size_t index = 0; index < summaries.size(); ++index) {
            if (index != 0) {
                json += ',';
            }
            const auto& summary = summaries[index];
            const auto total = summary.quadrantInstances[0] +
                summary.quadrantInstances[1] +
                summary.quadrantInstances[2] +
                summary.quadrantInstances[3];
            json += "{\"form_key\":" +
                JsonString(FormKeyText(summary.key)) +
                ",\"runtime_form_id\":" +
                std::to_string(summary.runtimeFormId) +
                ",\"instances\":" + std::to_string(total) +
                ",\"quadrants\":[" +
                std::to_string(summary.quadrantInstances[0]) + ',' +
                std::to_string(summary.quadrantInstances[1]) + ',' +
                std::to_string(summary.quadrantInstances[2]) + ',' +
                std::to_string(summary.quadrantInstances[3]) +
                "],\"packed_fnv1a64\":" +
                JsonString(Hex64(summary.packedDigest)) + "}";
        }
        json += ']';
        return json;
    }

    std::string_view WaterResolutionStatusText(
        ogc::WaterResolutionStatus status)
    {
        switch (status) {
        case ogc::WaterResolutionStatus::resolvedCell:
            return "resolved-cell";
        case ogc::WaterResolutionStatus::resolvedWorldspace:
            return "resolved-worldspace";
        case ogc::WaterResolutionStatus::noWater:
            return "no-water";
        case ogc::WaterResolutionStatus::interior:
            return "interior";
        case ogc::WaterResolutionStatus::missingCellFlags:
            return "missing-cell-flags";
        case ogc::WaterResolutionStatus::missingWorldspace:
            return "missing-worldspace";
        case ogc::WaterResolutionStatus::missingParent:
            return "missing-parent";
        case ogc::WaterResolutionStatus::missingWorldspaceDefault:
            return "missing-worldspace-default";
        case ogc::WaterResolutionStatus::parentCycle:
            return "parent-cycle";
        }
        return "unknown";
    }

    std::string_view BaseLandCompileStatusText(
        ogc::BaseLandCompileStatus status)
    {
        switch (status) {
        case ogc::BaseLandCompileStatus::ready:
            return "ready";
        case ogc::BaseLandCompileStatus::invalidInput:
            return "invalid-input";
        case ogc::BaseLandCompileStatus::unsupportedWater:
            return "unsupported-water";
        case ogc::BaseLandCompileStatus::missingGrassDefinition:
            return "missing-grass-definition";
        case ogc::BaseLandCompileStatus::invalidGrassDefinition:
            return "invalid-grass-definition";
        case ogc::BaseLandCompileStatus::missingHeightData:
            return "missing-height-data";
        case ogc::BaseLandCompileStatus::missingNormalData:
            return "missing-normal-data";
        case ogc::BaseLandCompileStatus::invalidSurface:
            return "invalid-surface";
        case ogc::BaseLandCompileStatus::unsupportedSurfaceFallback:
            return "unsupported-surface-fallback";
        case ogc::BaseLandCompileStatus::unsupportedScene:
            return "unsupported-scene";
        case ogc::BaseLandCompileStatus::sceneQueryFailed:
            return "scene-query-failed";
        case ogc::BaseLandCompileStatus::workLimitExceeded:
            return "work-limit-exceeded";
        }
        return "unknown";
    }

    std::string_view CollisionScenePreflightStatusText(
        ogc::CollisionScenePreflightCellStatus status)
    {
        using Status = ogc::CollisionScenePreflightCellStatus;
        switch (status) {
        case Status::ready: return "ready";
        case Status::missingPhysicalCell: return "missing-physical-cell";
        case Status::invalidInput: return "invalid-input";
        case Status::unsupportedCellIdentity: return "unsupported-cell-identity";
        case Status::incompleteDirectReferences:
            return "incomplete-direct-references";
        case Status::unsupportedCollisionLayer:
            return "unsupported-collision-layer";
        case Status::resourceLimit: return "resource-limit";
        case Status::allocationFailure: return "allocation-failure";
        }
        return "unknown";
    }

    std::string_view CollisionSceneReferenceStatusText(
        ogc::NifCollisionReferencePlacementStatus status)
    {
        using Status = ogc::NifCollisionReferencePlacementStatus;
        switch (status) {
        case Status::normalizedReferenceSpaceReady: return "ready";
        case Status::notAttempted: return "not-attempted";
        case Status::unsupportedMembership: return "unsupported-membership";
        case Status::physicalBlocked: return "physical-blocked";
        case Status::assetUnavailable: return "asset-unavailable";
        case Status::ownerUnavailable: return "owner-unavailable";
        case Status::invalidInput: return "invalid-input";
        case Status::nonFiniteInput: return "non-finite-input";
        case Status::unsupportedRotationDomain:
            return "unsupported-rotation-domain";
        case Status::zeroScale: return "zero-scale";
        case Status::arithmeticOverflow: return "arithmetic-overflow";
        case Status::nonFiniteOutput: return "non-finite-output";
        case Status::floatRangeOverflow: return "float-range-overflow";
        case Status::degenerateAfterFloatConversion:
            return "degenerate-after-float-conversion";
        case Status::resourceLimit: return "resource-limit";
        case Status::allocationFailure: return "allocation-failure";
        }
        return "unknown";
    }

    // The collision scene and reference statuses are already normalized from
    // their typed result enums above. Keep the ray-placement gate explicit:
    // operational statuses win over reference non-readiness, so a failed
    // scene cannot be downgraded to a semantic "blocked" result merely
    // because no reference placement was attempted.
    std::string_view CollisionRayPlacementUnavailableStatus(
        std::string_view sceneStatus,
        std::string_view referenceStatus) noexcept
    {
        const auto operational = [](std::string_view status) noexcept {
            return status == "invalid-input" ||
                status == "resource-limit" ||
                status == "allocation-failure" ||
                status == "unknown";
        };
        if (operational(sceneStatus) || operational(referenceStatus)) {
            return "failed";
        }

        const auto semantic = [](std::string_view status) noexcept {
            return status == "missing-physical-cell" ||
                status == "unsupported-cell-identity" ||
                status == "incomplete-direct-references" ||
                status == "unsupported-collision-layer" ||
                status == "not-attempted" ||
                status == "unsupported-membership" ||
                status == "physical-blocked" ||
                status == "asset-unavailable" ||
                status == "owner-unavailable";
        };
        if (semantic(sceneStatus) || semantic(referenceStatus)) {
            return "blocked";
        }

        // A provider that is absent for any unrecognized status is an
        // operational contract failure, not an empty/semantic scene.
        return "failed";
    }

    std::string_view GrassLinkSelectionStatusText(const CellJob& job)
    {
        if (job.perTextureCappedAnchorLinks != 0 ||
            job.totalCappedAnchorLinks != 0) {
            return "capped";
        }
        if (job.selectedAnchorGrassLinks == 0) {
            return "empty";
        }
        return "ready";
    }

    std::string_view LogicalCgidAssemblyStatusText(
        ogc::LogicalCgidAssemblyStatus status)
    {
        switch (status) {
        case ogc::LogicalCgidAssemblyStatus::ready:
            return "ready";
        case ogc::LogicalCgidAssemblyStatus::invalidPlacement:
            return "invalid-placement";
        case ogc::LogicalCgidAssemblyStatus::invalidInput:
            return "invalid-input";
        case ogc::LogicalCgidAssemblyStatus::missingGeometry:
            return "missing-geometry";
        case ogc::LogicalCgidAssemblyStatus::invalidGeometry:
            return "invalid-geometry";
        case ogc::LogicalCgidAssemblyStatus::parameterBatchTooLarge:
            return "parameter-batch-too-large";
        case ogc::LogicalCgidAssemblyStatus::patchConstructionFailed:
            return "patch-construction-failed";
        }
        return "unknown";
    }

    std::string FoldAsciiCase(std::string_view value)
    {
        std::string folded(value);
        for (auto& character : folded) {
            if (character >= 'A' && character <= 'Z') {
                character = static_cast<char>(character - 'A' + 'a');
            }
        }
        return folded;
    }

    void Emit(std::string_view fields)
    {
        std::cout << "{\"schema_version\":1," << fields << "}\n"
                  << std::flush;
    }

    void EmitError(std::string_view message)
    {
        Emit("\"event\":\"error\",\"message\":" + JsonString(message));
    }

    void EmitCollisionScenePreflightFailure(std::string_view message)
    {
        EmitError(message);
        Emit(
            "\"event\":\"collision-scene-preflight-summary\","
            "\"result\":\"not-established\","
            "\"outcome\":\"failed\","
            "\"operational_failure\":true,"
            "\"failure_reason\":" + JsonString(message) +
            ",\"native_scene_complete\":false,"
            "\"cells_total\":0,\"ready_cells\":0,"
            "\"provider_ready_cells\":0,\"provider_scenes\":0,"
            "\"provider_query_workspace\":0,"
            "\"unresolved_blocker_mask\":0");
        Emit(
            "\"event\":\"collision-scene-preflight-outcome\","
            "\"outcome\":\"failed\","
            "\"status\":\"operational-failure\","
            "\"native_scene_complete\":false,"
            "\"error\":" + JsonString(message));
    }

    std::string JsonStringArray(const std::vector<std::string>& values)
    {
        std::string output = "[";
        for (std::size_t index = 0; index < values.size(); ++index) {
            if (index != 0u) {
                output += ',';
            }
            output += JsonString(values[index]);
        }
        output += ']';
        return output;
    }

    // Collision diagnostics must describe the settings that actually reached
    // the provider.  In particular, a future admitted file configuration has
    // no CLI manual optionals to dereference here.  Keep the unresolved mask
    // explicit instead of manufacturing a value for it.
    std::string CollisionRaySettingsJson(
        const ogc::NgioCollisionSettings& settings)
    {
        const auto values =
            ogc::NgioCollisionRayDiagnosticValuesFromSettings(settings);
        return ",\"collision_ray_depth\":" +
            JsonNumber(values.rayDepth) +
            ",\"collision_ray_height\":" +
            JsonNumber(values.rayHeight) +
            ",\"collision_layer_mask\":" +
            (values.collisionLayerMask ?
                std::to_string(*values.collisionLayerMask) : "null");
    }

    std::string CollisionPlacementPolicy(
        const ogc::NgioCollisionSettings& settings)
    {
        switch (settings.rayCastMode) {
        case ogc::NgioRayCastMode::legacyRay:
            return "project-normalized-legacy-ray-placement";
        case ogc::NgioRayCastMode::capsule:
            return "project-normalized-capsule-phantom-placement";
        case ogc::NgioRayCastMode::box:
            return "project-normalized-box-phantom-placement";
        case ogc::NgioRayCastMode::unknown:
            return "project-normalized-unknown-placement";
        }
        return "project-normalized-unknown-placement";
    }

    std::string CollisionQueryPolicy(
        const ogc::NgioCollisionSettings& settings)
    {
        switch (settings.rayCastMode) {
        case ogc::NgioRayCastMode::legacyRay:
            return "project-normalized-legacy-ray";
        case ogc::NgioRayCastMode::capsule:
            return "project-normalized-capsule-phantom";
        case ogc::NgioRayCastMode::box:
            return "project-normalized-box-phantom";
        case ogc::NgioRayCastMode::unknown:
            return "project-normalized-unknown";
        }
        return "project-normalized-unknown";
    }

    void EmitNgioCollisionConfigEvent(
        const ogc::NgioCollisionConfigResolution& resolution,
        std::string_view status,
        const std::vector<std::string>& blockers,
        std::string_view conversionError = {})
    {
        Emit(
            "\"event\":\"collision-settings\",\"status\":" +
            JsonString(status) +
            ",\"path\":" + JsonString(resolution.metadata.path) +
            ",\"bytes\":" + std::to_string(resolution.metadata.bytes) +
            ",\"sha256\":" + JsonString(resolution.metadata.sha256) +
            ",\"parser_contract\":" +
                JsonString(resolution.metadata.parserContract) +
            ",\"parser_version\":" +
                JsonString(resolution.metadata.parserVersion) +
            ",\"source_commit\":" +
                JsonString(resolution.metadata.sourceCommit) +
            ",\"declared_mode\":" +
                std::to_string(resolution.value.rayCastMode.declared) +
            ",\"effective_mode\":" +
                std::to_string(resolution.value.rayCastMode.effective) +
            ",\"declared_mode_source\":" +
                JsonString(resolution.value.rayCastMode.declaredProvenance.source) +
            ",\"effective_mode_source\":" +
                JsonString(resolution.value.rayCastMode.effectiveProvenance.source) +
            ",\"collision_layer_mask\":" +
                std::to_string(resolution.value.collisionLayerMask.effective) +
            ",\"pinned_mode_assignment_defect\":" +
                (resolution.value.pinnedRayCastModeAssignmentDefect ?
                    "true" : "false") +
            ",\"blockers\":" + JsonStringArray(blockers) +
            ",\"error\":" +
                (conversionError.empty() ?
                    (resolution.error.empty() ? "null" :
                        JsonString(resolution.error)) :
                    JsonString(conversionError)));
    }

    std::string NgioCollisionFormListKindText(
        ogc::NgioCollisionFormListKind kind)
    {
        switch (kind) {
        case ogc::NgioCollisionFormListKind::ignoredBases:
            return "ignored-bases";
        case ogc::NgioCollisionFormListKind::ignoredGrass:
            return "ignored-grass";
        case ogc::NgioCollisionFormListKind::ignoredTextures:
            return "ignored-textures";
        case ogc::NgioCollisionFormListKind::cliffBases:
            return "cliff-bases";
        }
        return "unknown";
    }

    void EmitNgioCollisionConfigBindingEvent(
        const ogc::NgioCollisionConfigResolution& resolution,
        const ogc::NgioCollisionConfigBindingResult& binding)
    {
        std::string lists = "[";
        for (std::size_t index = 0u; index < binding.lists.size(); ++index) {
            if (index != 0u) {
                lists += ',';
            }
            const auto& list = binding.lists[index];
            lists += "{\"kind\":" +
                JsonString(NgioCollisionFormListKindText(list.kind)) +
                ",\"setting\":" + JsonString(list.setting) +
                ",\"input_entries\":" +
                std::to_string(list.inputEntries) +
                ",\"bound_entries\":" +
                std::to_string(list.boundEntries) +
                ",\"provenance\":" + JsonString(list.provenance) +
                ",\"line\":" +
                (list.line ? std::to_string(*list.line) : "null") + "}";
        }
        lists += ']';
        Emit(
            "\"event\":\"collision-settings-binding\",\"status\":" +
            JsonString(ogc::NgioCollisionConfigStatusText(binding.status)) +
            ",\"path\":" + JsonString(resolution.metadata.path) +
            ",\"binding_policy\":\"project-normalized-load-order-formkey-v1\","
            "\"lists\":" + lists +
            ",\"blockers\":" + JsonStringArray(binding.blockers) +
            ",\"error\":" +
            (binding.error.empty() ? "null" : JsonString(binding.error)));
    }

    bool ReadFile(const std::filesystem::path& path, std::vector<std::byte>& bytes)
    {
        std::ifstream stream(path, std::ios::binary | std::ios::ate);
        if (!stream) {
            return false;
        }
        const auto end = stream.tellg();
        if (end < 0) {
            return false;
        }
        bytes.resize(static_cast<std::size_t>(end));
        stream.seekg(0, std::ios::beg);
        stream.read(
            reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        return static_cast<bool>(stream) || bytes.empty();
    }

    double SecondsSince(std::chrono::steady_clock::time_point start)
    {
        return std::chrono::duration<double>(
            std::chrono::steady_clock::now() - start).count();
    }

    // Wall time per phase of main, in order (phase-times event). Each Mark
    // closes the running phase and starts the next.
    // Times one item of a step (a plugin, a cell, a file) into its slot.
    struct ItemTimer
    {
        float& seconds;
        std::chrono::steady_clock::time_point start{ std::chrono::steady_clock::now() };
        ~ItemTimer() { seconds = static_cast<float>(SecondsSince(start)); }
    };

    template <typename Job>
    std::string CellText(const Job& job)
    {
        return job.worldspaceEditorId + " (" + std::to_string(job.coordinates[0]) +
            ',' + std::to_string(job.coordinates[1]) + ')';
    }

    // Keeps the slowest of a sequential loop's items.
    struct SlowestTimer
    {
        double& slowestSeconds;
        std::size_t& slowestPosition;
        std::size_t position;
        std::chrono::steady_clock::time_point start{ std::chrono::steady_clock::now() };
        ~SlowestTimer()
        {
            const auto seconds = SecondsSince(start);
            if (seconds > slowestSeconds) {
                slowestSeconds = seconds;
                slowestPosition = position;
            }
        }
    };

    struct PhaseDetail
    {
        std::size_t items{};
        double slowestSeconds{ -1.0 };
        std::string slowest;
        std::vector<std::pair<std::string, double>> parts;
    };

    struct PhaseClock
    {
        std::chrono::steady_clock::time_point last{ std::chrono::steady_clock::now() };
        std::string current{ "startup" };
        std::vector<std::pair<std::string, double>> done;
        // Per step: how many items it handled and the slowest one. Only
        // for the log; it changes nothing written.
        std::map<std::string, PhaseDetail> details;

        // seconds[i] < 0: item i was not timed (skipped).
        template <typename Describe>
        void Items(const std::string& phase, const std::vector<float>& seconds,
            Describe&& describe)
        {
            auto& detail = details[phase];
            std::size_t best = seconds.size();
            for (std::size_t i = 0; i < seconds.size(); ++i) {
                if (seconds[i] < 0.0F) {
                    continue;
                }
                ++detail.items;
                if (best == seconds.size() || seconds[i] > seconds[best]) {
                    best = i;
                }
            }
            if (best != seconds.size() && seconds[best] > detail.slowestSeconds) {
                detail.slowestSeconds = seconds[best];
                detail.slowest = describe(best);
            }
        }

        void Part(const std::string& phase, std::string name, double seconds)
        {
            details[phase].parts.emplace_back(std::move(name), seconds);
        }

        void Mark(std::string next)
        {
            const auto now = std::chrono::steady_clock::now();
            done.emplace_back(std::move(current),
                std::chrono::duration<double>(now - last).count());
            current = std::move(next);
            last = now;
        }
    };
    PhaseClock phases;

    double EstimateRemaining(
        double elapsed,
        std::size_t completed,
        std::size_t total)
    {
        if (completed == 0 || completed >= total) {
            return 0.0;
        }
        return elapsed * static_cast<double>(total - completed) /
            static_cast<double>(completed);
    }

    Key MakeKey(const ogc::FormKey& key)
    {
        return { key.plugin, key.localId };
    }

    std::string RecordProvenanceFields(
        std::span<const PluginInput> inputs,
        std::size_t pluginIndex,
        std::size_t recordIndex)
    {
        const auto& input = inputs[pluginIndex];
        // Scanner record indices are zero-based and include TES4. Its
        // validated payload offsets follow the 24-byte record headers.
        const auto& record = input.snapshot.Index().records[recordIndex];
        return "\"raw_form_id\":" + std::to_string(record.formId) +
            ",\"source_plugin\":" +
            JsonString(ogc::NormalizePluginName(input.snapshot.Header().name)) +
            ",\"source_plugin_index\":" + std::to_string(pluginIndex) +
            ",\"record_index\":" + std::to_string(recordIndex) +
            ",\"record_header_offset\":" +
            std::to_string(record.dataOffset - 24u) +
            ",\"payload_offset\":" + std::to_string(record.dataOffset) +
            ",\"payload_size\":" + std::to_string(record.dataSize) +
            ",\"header_flags\":" + std::to_string(record.flags);
    }

    void EmitLandSupplierConflicts(
        std::span<const CellJob> jobs,
        std::span<const PluginInput> inputs,
        const std::map<Key, CellDefinition>& cellDefinitions)
    {
        std::map<std::pair<Key, Key>, std::vector<const CellJob*>> groups;
        for (const auto& job : jobs) {
            groups[{ MakeKey(job.worldspace), MakeKey(job.cell) }].push_back(&job);
        }
        for (auto& [identity, candidates] : groups) {
            if (candidates.size() < 2u ||
                std::ranges::all_of(candidates, [&](const CellJob* candidate) {
                    return candidate->landscape == candidates.front()->landscape;
                })) {
                continue;
            }
            const auto cell = cellDefinitions.find(identity.second);
            if (cell == cellDefinitions.end()) {
                continue;
            }
            // Serialized source order is evidence for a future native load
            // trace. It neither chooses a supplier nor changes job order.
            std::ranges::sort(candidates, [](const CellJob* left,
                                             const CellJob* right) {
                return std::tie(
                           left->winningPluginIndex, left->winningRecordIndex) <
                    std::tie(right->winningPluginIndex, right->winningRecordIndex);
            });
            std::string candidateJson = "[";
            for (std::size_t index = 0; index < candidates.size(); ++index) {
                if (index != 0u) {
                    candidateJson += ',';
                }
                const auto& job = *candidates[index];
                const auto& record = inputs[job.winningPluginIndex].snapshot
                    .Index().records[job.winningRecordIndex];
                candidateJson += "{\"landscape\":" +
                    JsonString(FormKeyText(job.landscape)) + ',' +
                    RecordProvenanceFields(
                        inputs, job.winningPluginIndex, job.winningRecordIndex) +
                    ",\"raw_worldspace_form_id\":" +
                    std::to_string(record.worldspaceFormId) +
                    ",\"raw_cell_form_id\":" + std::to_string(record.cellFormId) +
                    ",\"child_group_type\":" +
                    std::to_string(record.cellChildGroupType) +
                    ",\"is_form_key_winner\":true}";
            }
            candidateJson += ']';
            const auto& job = *candidates.front();
            const auto& cellSource = cell->second.source;
            Emit(
                "\"event\":\"land-supplier-conflict\",\"worldspace\":" +
                JsonString(FormKeyText(job.worldspace)) +
                ",\"cell\":" + JsonString(FormKeyText(job.cell)) +
                ",\"candidate_scope\":\"current-form-key-winners-only\","
                "\"order_semantics\":\"serialized-input-provenance-only\","
                "\"native_supplier_status\":\"unresolved\","
                "\"winning_cell_source\":{" +
                RecordProvenanceFields(
                    inputs, cellSource.pluginIndex, cellSource.recordIndex) +
                "},\"candidates\":" + candidateJson);
        }
    }

    template <class T>
    bool CheckedAccumulate(T& total, T value)
    {
        static_assert(std::is_unsigned_v<T>);
        if (value > (std::numeric_limits<T>::max)() - total) {
            return false;
        }
        total += value;
        return true;
    }

    bool CheckedSignedAccumulate(
        std::int64_t& total,
        std::int64_t value)
    {
        if ((value > 0 &&
                total > (std::numeric_limits<std::int64_t>::max)() - value) ||
            (value < 0 &&
                total < (std::numeric_limits<std::int64_t>::min)() - value)) {
            return false;
        }
        total += value;
        return true;
    }

    std::string_view GrassSettingSourceKindText(
        ogc::GrassSettingSourceKind kind)
    {
        switch (kind) {
        case ogc::GrassSettingSourceKind::compiledDefault:
            return "compiled-default";
        case ogc::GrassSettingSourceKind::settingsFile:
            return "settings-file";
        case ogc::GrassSettingSourceKind::commandLine:
            return "command-line";
        }
        return "unknown";
    }

    struct InMemoryCgidValidationResult
    {
        std::size_t measuredBytes{};
        std::size_t encodedBytes{};
        std::string sha256;
        std::string error;
        bool roundTrip{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty() && roundTrip;
        }
    };

    InMemoryCgidValidationResult ValidateInMemoryCgid(
        const ogc::CgidFile& expectedFile,
        std::span<const std::byte> encodedBytes)
    {
        InMemoryCgidValidationResult result;
        const auto expectedMeasured = ogc::MeasureCgid(expectedFile);
        if (!expectedMeasured) {
            result.error = "expected CGID measurement failed: " +
                expectedMeasured.error;
            return result;
        }
        result.measuredBytes = expectedMeasured.value;
        result.encodedBytes = encodedBytes.size();
        if (result.measuredBytes != result.encodedBytes) {
            result.error = "encoded CGID size differs from measured size";
            return result;
        }
        const auto decoded = ogc::DecodeCgid(encodedBytes);
        if (!decoded) {
            result.error = "strict in-memory CGID decode failed: " +
                decoded.error;
            return result;
        }
        const auto decodedMeasured = ogc::MeasureCgid(decoded.value);
        if (!decodedMeasured || decodedMeasured.value != encodedBytes.size()) {
            result.error = decodedMeasured ?
                "strict decoded CGID size differs from encoded size" :
                "strict decoded CGID measurement failed: " +
                    decodedMeasured.error;
            return result;
        }
        const auto decodedRoundTrip = ogc::EncodeCgid(decoded.value);
        if (!decodedRoundTrip || decodedRoundTrip.value.size() !=
                encodedBytes.size() ||
            !std::equal(
                decodedRoundTrip.value.begin(),
                decodedRoundTrip.value.end(),
                encodedBytes.begin(),
                encodedBytes.end())) {
            result.error = decodedRoundTrip ?
                "strict decoded CGID round trip is not byte exact" :
                "strict decoded CGID re-encode failed: " +
                    decodedRoundTrip.error;
            return result;
        }
        const auto expectedRoundTrip = ogc::EncodeCgid(expectedFile);
        if (!expectedRoundTrip || expectedRoundTrip.value.size() !=
                encodedBytes.size() ||
            !std::equal(
                expectedRoundTrip.value.begin(),
                expectedRoundTrip.value.end(),
                encodedBytes.begin(),
                encodedBytes.end())) {
            result.error = expectedRoundTrip ?
                "encoded CGID does not match the assembled semantic file" :
                "assembled CGID re-encode failed: " +
                    expectedRoundTrip.error;
            return result;
        }
        result.sha256 = ogc::ComputeSha256(encodedBytes);
        result.roundTrip = true;
        return result;
    }
}

int main(int argc, char** argv)
{
    const auto parsedCli = ogc::ParseCompilePlanCliArguments(argc, argv);
    if (parsedCli.status == ogc::CompilePlanCliStatus::help) {
        std::cout << ogc::CompilePlanCliHelpText() << std::flush;
        return EXIT_SUCCESS;
    }
    if (parsedCli.status == ogc::CompilePlanCliStatus::version) {
        std::cout << ogc::CompilePlanCliVersionText() << std::flush;
        return EXIT_SUCCESS;
    }
    if (!parsedCli) {
        EmitError(parsedCli.error);
        return EXIT_FAILURE;
    }
    const auto& cli = parsedCli.options;
    const bool compileBaseLand = cli.compileBaseLand;
    const bool collisionScenePreflight = cli.collisionScenePreflight;
    const bool collisionRayPlacementPreflight =
        cli.collisionRayPlacementPreflight;
    const bool collisionCgidAssemblyPreflight =
        cli.collisionCgidAssemblyPreflight;
    const bool generateGrass = cli.generateGrass;
    const bool replaceExisting = cli.replaceExisting;
    const bool resumeIdentical = cli.resumeIdentical;
    const bool allowUnverifiedEmptyCgid = cli.allowUnverifiedEmptyCgid;
    const bool allowUnverifiedNoGrassWorldspace =
        cli.allowUnverifiedNoGrassWorldspace;
    const bool allowUnverifiedMissingLtex =
        cli.allowUnverifiedMissingLtex;
    const bool skipDuplicateDestinations =
        cli.skipDuplicateDestinations;
    const bool ngioTaskGrid = cli.ngioTaskGrid;
    const bool ngioAppendRegenerations = cli.ngioAppendRegenerations;
    const bool duplicateLandLastLoaded = cli.duplicateLandLastLoaded;
    const std::int32_t ngioGridsToLoad = cli.ngioGridsToLoad;
    const std::uint32_t threads = cli.threads;
    const bool selfCheck = cli.selfCheck;
    const auto typeDuplicationPolicy = cli.ngioExtendGrassCount ?
        ogc::CgidTypeDuplicationPolicy::ngioExtendGrassCount :
        ogc::CgidTypeDuplicationPolicy::stockEngine;
    const auto& outputGrassDirectory = cli.outputGrassDirectory;
    const auto& assetSourceTexts = cli.assetSourceTexts;
    const auto& settingsPaths = cli.settingsPaths;
    const auto& settingsOverrides = cli.settingsOverrides;
    const auto& pluginPaths = cli.pluginPaths;
    auto collisionRaySettings =
        ogc::NgioCollisionSettings::WithNormalizedProviderPolicies();
    std::optional<ogc::NgioCollisionConfigResolution>
        grassControlConfigResolution;
    std::optional<ogc::NgioBoundCollisionSettings>
        grassControlBoundSettings;
    if (collisionRayPlacementPreflight) {
        if (cli.grassControlIniPath) {
            grassControlConfigResolution =
                ogc::LoadExplicitNgioCollisionConfig(
                    *cli.grassControlIniPath);
            const auto& resolution = *grassControlConfigResolution;
            if (!resolution) {
                EmitNgioCollisionConfigEvent(
                    resolution,
                    ogc::NgioCollisionConfigStatusText(resolution.status),
                    resolution.blockers,
                    resolution.error);
                EmitError(
                    "grass-control-ini " + resolution.metadata.path + ": " +
                    (resolution.error.empty() ?
                        "configuration could not be resolved" :
                        resolution.error));
                return EXIT_FAILURE;
            }
            // File parsing and scalar validation happen before the load order
            // exists. Form-list binding is intentionally deferred until the
            // explicit plugin snapshots and winning index are available.
            auto fileOnlyConfig = resolution.value;
            fileOnlyConfig.ignoredForms.effective.clear();
            fileOnlyConfig.textureForms.effective.clear();
            fileOnlyConfig.ignoredGrassForms.effective.clear();
            fileOnlyConfig.cliffForms.effective.clear();
            fileOnlyConfig.cliffsEnabled.effective = false;
            const auto converted = ogc::ConvertNgioCollisionConfig(
                fileOnlyConfig);
            if (!converted) {
                EmitNgioCollisionConfigEvent(
                    resolution,
                    ogc::NgioCollisionConfigStatusText(converted.status),
                    converted.blockers,
                    converted.error);
                EmitError(
                    "grass-control-ini " + resolution.metadata.path +
                    " is unsupported for normalized collision preflight: " +
                    converted.error);
                return EXIT_FAILURE;
            }
            EmitNgioCollisionConfigEvent(
                resolution,
                ogc::NgioCollisionConfigStatusText(converted.status),
                converted.blockers);
            // Scalars are already validated and can safely describe the
            // pre-load-order start event.  Typed FormKey spans are not
            // installed until the binder below owns their storage.
            collisionRaySettings = converted.settings;
        }
        else {
            collisionRaySettings.rayCastEnabled = true;
            collisionRaySettings.cliffsEnabled = false;
            collisionRaySettings.rayCastMode = ogc::NgioRayCastMode::legacyRay;
            collisionRaySettings.rayDepth = *cli.collisionRayDepth;
            collisionRaySettings.rayHeight = *cli.collisionRayHeight;
            collisionRaySettings.textureWidth = 0.0F;
            collisionRaySettings.widthMultiplier = 1.0F;
            collisionRaySettings.collisionLayerMask = *cli.collisionLayerMask;
        }
    }
    if (generateGrass) {
        const auto outputError =
            ogc::ValidateCgidOutputRunPath(outputGrassDirectory);
        if (!outputError.empty()) {
            EmitError("output Grass directory: " + outputError);
            return EXIT_FAILURE;
        }
    }
    const auto pluginCount = pluginPaths.size();

    ogc::ExplicitAssetSourcesResult assetSources;
    if (generateGrass || collisionScenePreflight ||
        collisionCgidAssemblyPreflight) {
        std::vector<std::string_view> sourceViews;
        sourceViews.reserve(assetSourceTexts.size());
        for (const auto& source : assetSourceTexts) {
            sourceViews.push_back(source);
        }
        const auto parsedSources =
            ogc::ParseExplicitAssetSourceSpecs(sourceViews);
        if (!parsedSources) {
            EmitError(
                "asset source " +
                std::to_string(parsedSources.errorInputIndex.value_or(0u)) +
                ": " + parsedSources.error);
            return EXIT_FAILURE;
        }
        assetSources = ogc::CreateExplicitAssetSources(
            parsedSources.specifications);
        if (!assetSources) {
            EmitError(
                "asset source " +
                std::to_string(assetSources.errorInputIndex.value_or(0u)) +
                ": " + assetSources.error);
            return EXIT_FAILURE;
        }
    }

    const auto fileSettings =
        ogc::LoadExplicitGrassSettingsFiles(settingsPaths);
    if (!fileSettings) {
        std::ostringstream message;
        message << "settings error";
        if (!fileSettings.errorPath.empty()) {
            message << " in " << fileSettings.errorPath;
        }
        if (fileSettings.errorLine) {
            message << ':' << *fileSettings.errorLine;
        }
        message << ": " << fileSettings.error;
        EmitError(message.str());
        return EXIT_FAILURE;
    }
    const auto resolvedSettings = ogc::ApplyGrassSettingsOverrides(
        fileSettings.value.settings,
        settingsOverrides);
    if (!resolvedSettings) {
        EmitError("settings error: " + resolvedSettings.error);
        return EXIT_FAILURE;
    }
    if (compileBaseLand &&
        (resolvedSettings.value.minGrassSize.effective < 1 ||
        resolvedSettings.value.minGrassSize.effective > 256 ||
        resolvedSettings.value.maxGrassTypesPerTexure.effective < 0)) {
        EmitError(
            "settings error: base-LAND mode requires iMinGrassSize 1..256 "
            "and nonnegative iMaxGrassTypesPerTexure");
        return EXIT_FAILURE;
    }
    ogc::BaseLandCompileSettings compileSettings;
    compileSettings.minGrassSize =
        resolvedSettings.value.minGrassSize.effective;
    compileSettings.maxGrassTypesPerTexture =
        resolvedSettings.value.maxGrassTypesPerTexure.effective;
    compileSettings.textureThreshold =
        resolvedSettings.value.texturePctThreshold.effective;

    const auto started = std::chrono::steady_clock::now();
    std::size_t totalBytes = 0;
    for (const auto& pluginPath : pluginPaths) {
        std::error_code error;
        const auto size = std::filesystem::file_size(pluginPath, error);
        if (error || size > (std::numeric_limits<std::size_t>::max)() - totalBytes) {
            EmitError(std::string("could not inspect ") + pluginPath.string());
            return EXIT_FAILURE;
        }
        totalBytes += static_cast<std::size_t>(size);
    }
    Emit(
        "\"event\":\"start\",\"compiler_version\":" +
        JsonString(OGC_VERSION) + ",\"plugins_total\":" +
        std::to_string(pluginCount) + ",\"input_bytes_total\":" +
        std::to_string(totalBytes) +
        ",\"placement_mode\":" +
        JsonString(generateGrass ? "base-land-cgid" :
            (compileBaseLand ? "base-land-logical" : "plan-only")) +
        ",\"collision_scene_mode\":" +
        JsonString(collisionRayPlacementPreflight ?
            CollisionPlacementPolicy(collisionRaySettings) :
            (collisionScenePreflight ?
                "project-normalized-direct-slice-preflight" : "not-requested")) +
        ",\"collision_scene_native_complete\":" +
        (collisionScenePreflight ? "false" : "null") +
        ",\"scene_query_mode\":" + JsonString(
            collisionRayPlacementPreflight ?
                CollisionQueryPolicy(collisionRaySettings) :
                "primary-terrain-only") +
        ",\"collision_ray_placement_enabled\":" +
        (collisionRayPlacementPreflight ? "true" : "false") +
        (collisionCgidAssemblyPreflight ?
            ",\"collision_cgid_assembly_enabled\":true,"
            "\"collision_cgid_assembly_policy\":\"project-normalized-collision-logical-cgid\","
            "\"collision_cgid_publication_authorized\":false,"
            "\"collision_cgid_output_written\":false,"
            "\"collision_cgid_native_empty_policy_established\":false" :
            std::string{}) +
        (collisionRayPlacementPreflight ?
            CollisionRaySettingsJson(collisionRaySettings) : std::string{}) +
        ",\"estimated_output_bytes\":null,"
        "\"estimate_status\":" +
        JsonString(compileBaseLand ? "waiting-for-logical-placement" :
                                     "waiting-for-placement-model") +
        ","
        "\"grass_anchor_model\":\"captured-inset-1-half-extent-128\","
        "\"max_grass_types_per_texture\":" +
        std::to_string(
            resolvedSettings.value.maxGrassTypesPerTexure.effective) +
        ",\"max_grass_params_per_anchor\":" +
        std::to_string(ogc::kMaximumGrassParamsPerAnchor) +
        ","
        "\"scheduling_policy\":\"deterministic-offline-worldspace-y-x\","
        "\"worldspace_scope\":\"all-winning-primary-land-jobs\","
        "\"ngio_worldspace_filter_status\":\"not-applied\","
        "\"ngio_direct_task_grid_status\":" +
            std::string(ngioTaskGrid ? "\"applied\"" : "\"not-applied\""));
    if (generateGrass || collisionScenePreflight ||
        collisionCgidAssemblyPreflight) {
        for (const auto& source : assetSources.specifications) {
            Emit(
                "\"event\":\"asset-source\",\"index\":" +
                std::to_string(source.inputIndex) +
                ",\"kind\":" + JsonString(
                    source.kind ==
                        ogc::ExplicitAssetSourceKind::looseDataDirectory ?
                        "loose" : "bsa") +
                ",\"path\":" + JsonString(source.path.string()) +
                ",\"priority\":\"explicit-highest-to-lowest\"");
        }
    }
    for (std::size_t index = 0;
         index < fileSettings.value.inputs.size();
         ++index) {
        const auto& input = fileSettings.value.inputs[index];
        Emit(
            "\"event\":\"settings-input\",\"index\":" +
            std::to_string(index) + ",\"path\":" +
            JsonString(input.sourcePath) + ",\"bytes\":" +
            std::to_string(input.bytes) + ",\"sha256\":" +
            JsonString(input.sha256) +
            ",\"precedence\":\"explicit-cli-order\"");
    }
    const auto settingJson = [&](std::string_view key,
                             const auto& setting) {
        return "\"event\":\"setting\",\"section\":\"Grass\",\"key\":" +
            JsonString(key) + ",\"raw\":" +
            JsonNumber(setting.raw) + ",\"effective\":" +
            JsonNumber(setting.effective) + ",\"source_kind\":" +
            JsonString(GrassSettingSourceKindText(setting.provenance.kind)) +
            ",\"source\":" + JsonString(setting.provenance.source) +
            ",\"source_input_index\":" +
            (setting.provenance.inputIndex ?
                std::to_string(*setting.provenance.inputIndex) : "null") +
            ",\"source_line\":" +
            (setting.provenance.line ?
                std::to_string(*setting.provenance.line) : "null") +
            ",\"precedence\":\"explicit-cli-order\","
            "\"native_ini_precedence_status\":\"unverified\"";
    };
    Emit(settingJson(
        ogc::kMinGrassSizeSettingKey,
        resolvedSettings.value.minGrassSize));
    Emit(settingJson(
        ogc::kMaxGrassTypesPerTexureSettingKey,
        resolvedSettings.value.maxGrassTypesPerTexure));
    Emit(settingJson(
        ogc::kTexturePctThresholdSettingKey,
        resolvedSettings.value.texturePctThreshold));

    phases.Mark("scan");
    std::vector<PluginInput> inputs;
    inputs.reserve(static_cast<std::size_t>(pluginCount));
    std::size_t scannedBytes = 0;
    // Read, index and hash the plugins in parallel; report them in load
    // order, stopping at the first failure as before.
    std::vector<ogc::PluginSnapshotResult> scans(pluginPaths.size());
    std::vector<char> readFailed(pluginPaths.size());
    std::vector<float> scanSeconds(pluginPaths.size(), -1.0F);
    ParallelFor(pluginPaths.size(), threads, [&](std::size_t index) {
        const ItemTimer timer{ scanSeconds[index] };
        std::vector<std::byte> bytes;
        if (!ReadFile(pluginPaths[index], bytes)) {
            readFailed[index] = 1;
            return;
        }
        scans[index] = ogc::ScanPluginSnapshot(
            std::move(bytes), pluginPaths[index].filename().string());
    });
    phases.Items("scan", scanSeconds, [&](std::size_t index) {
        return pluginPaths[index].filename().string();
    });
    for (std::size_t scanIndex = 0; scanIndex < pluginPaths.size(); ++scanIndex) {
        const auto& pluginPath = pluginPaths[scanIndex];
        if (readFailed[scanIndex] != 0) {
            EmitError("could not read " + pluginPath.string());
            return EXIT_FAILURE;
        }
        auto& snapshot = scans[scanIndex];
        if (!snapshot) {
            EmitError(
                pluginPath.string() + ": scan failed at byte " +
                std::to_string(snapshot.errorOffset) + ": " + snapshot.error);
            return EXIT_FAILURE;
        }
        const auto& scanned = *snapshot.value;
        Emit(
            "\"event\":\"plugin-input\",\"index\":" +
            std::to_string(inputs.size()) +
            ",\"path\":" + JsonString(pluginPath.string()) +
            ",\"plugin\":" + JsonString(scanned.Header().name) +
            ",\"bytes\":" + std::to_string(scanned.Bytes().size()) +
            ",\"sha256\":" +
            JsonString(scanned.Sha256()) +
            ",\"precedence\":\"explicit-load-order\"");
        scannedBytes += scanned.Bytes().size();
        const auto elapsed = SecondsSince(started);
        Emit(
            "\"event\":\"progress\",\"stage\":\"scan\","
            "\"plugin\":" + JsonString(scanned.Header().name) +
            ",\"completed\":" + std::to_string(scannedBytes) +
            ",\"total\":" + std::to_string(totalBytes) +
            ",\"eta_seconds\":" + std::to_string(EstimateRemaining(
                elapsed, scannedBytes, totalBytes)));
        inputs.push_back(PluginInput{ pluginPath, std::move(*snapshot.value) });
    }

    // The object-aware scene needs only the plugins and the archives, both
    // read-only from here on: build it while the cells are planned. Declared
    // after both, so an early return waits for it before they go away.
    // Background build time of the object scene (seconds).
    std::atomic<double> objectSceneBuildSeconds{ 0.0 };
    std::future<ogc::NgioWorldBuildResult> objectSceneBuild;
    if (cli.objectAware) {
        std::vector<const ogc::ScannedPluginSnapshot*> snapshots;
        for (const auto& input : inputs) {
            snapshots.push_back(&input.snapshot);
        }
        ogc::NgioWorldBuildOptions buildOptions;
        buildOptions.threads = threads;
        buildOptions.auditBoxes = std::getenv("OGC_IMPROVED_AUDIT") != nullptr;
        buildOptions.visualMeshes = cli.improved && !cli.improvedNoVisual;
        objectSceneBuild = std::async(std::launch::async,
            [snapshots = std::move(snapshots), &assetSources, buildOptions,
                &objectSceneBuildSeconds] {
                const auto buildStarted = std::chrono::steady_clock::now();
                auto result = ogc::BuildNgioCollisionWorld(
                    snapshots, assetSources.sources, buildOptions);
                objectSceneBuildSeconds = SecondsSince(buildStarted);
                return result;
            });
    }

    phases.Mark("resolve");
    std::vector<ogc::PluginHeader> headers;
    std::vector<ogc::PluginIndex> indexes;
    headers.reserve(inputs.size());
    indexes.reserve(inputs.size());
    for (const auto& input : inputs) {
        headers.push_back(input.snapshot.Header());
        indexes.push_back(input.snapshot.Index());
    }
    const auto winners = ogc::ResolveWinningRecords(headers, indexes);
    if (!winners) {
        EmitError("load-order resolution failed: " + winners.error);
        return EXIT_FAILURE;
    }
    const auto resolver = ogc::FormIdResolver::Create(headers);
    if (!resolver) {
        EmitError("FormID resolver creation failed: " + resolver.error);
        return EXIT_FAILURE;
    }
    Emit(
        "\"event\":\"resolution\",\"winning_records\":" +
        std::to_string(winners.value.size()));

    // Research oracle: replay an engine run's ray-cast rejections.
    std::unique_ptr<ogc::SceneRejectionReplay> rejectionReplay;
    if (cli.replayNgioRejectionsPath) {
        std::string replayError;
        rejectionReplay = ogc::SceneRejectionReplay::Load(
            *cli.replayNgioRejectionsPath, replayError);
        if (!rejectionReplay) {
            EmitError(replayError);
            return EXIT_FAILURE;
        }
        Emit(
            "\"event\":\"rejection-replay-input\",\"cells\":" +
            std::to_string(rejectionReplay->Summarize().cells) +
            ",\"rejections\":" +
            std::to_string(rejectionReplay->Summarize().rejections));
    }

    if (grassControlConfigResolution &&
        grassControlConfigResolution->status ==
            ogc::NgioCollisionConfigStatus::ready) {
        const auto winningIndexResult = ogc::WinningRecordIndex::Create(
            winners.value,
            indexes,
            resolver.value);
        if (!winningIndexResult) {
            EmitError("load-order winning-record index failed: " +
                winningIndexResult.error);
            return EXIT_FAILURE;
        }
        const auto& config = grassControlConfigResolution->value;
        const bool hasBoundText =
            !config.ignoredForms.effective.empty() ||
            !config.ignoredGrassForms.effective.empty() ||
            !config.textureForms.effective.empty() ||
            !config.cliffForms.effective.empty() ||
            config.cliffsEnabled.effective;
        auto binding = ogc::BindNgioCollisionConfig(
            config,
            headers,
            resolver.value,
            winningIndexResult.value);
        if (hasBoundText || !binding) {
            EmitNgioCollisionConfigBindingEvent(
                *grassControlConfigResolution,
                binding);
        }
        if (!binding) {
            EmitError(
                "grass-control-ini " +
                grassControlConfigResolution->metadata.path +
                " FormID binding is unsupported: " + binding.error);
            return EXIT_FAILURE;
        }
        grassControlBoundSettings.emplace(std::move(*binding.value));
        collisionRaySettings = grassControlBoundSettings->View();
    }

    std::optional<ogc::CollisionScenePreflightContext>
        collisionScenePreflightContext;
    if (collisionScenePreflight) {
        std::vector<const ogc::ScannedPluginSnapshot*> snapshots;
        snapshots.reserve(inputs.size());
        for (const auto& input : inputs) {
            snapshots.push_back(&input.snapshot);
        }
        const auto preflight = ogc::BuildCollisionScenePreflight(
            snapshots,
            assetSources.sources);
        if (!preflight) {
            EmitCollisionScenePreflightFailure(
                "collision scene preflight prerequisites failed: " +
                preflight.error);
            return EXIT_FAILURE;
        }
        collisionScenePreflightContext.emplace(std::move(preflight.context));
        const auto& physicalCounters =
            collisionScenePreflightContext->physicalReferences.Counters();
        const auto& authoringCounters =
            collisionScenePreflightContext->authoring.Counters();
        Emit(
            "\"event\":\"collision-scene-preflight-prerequisites\","
            "\"result\":\"ready\","
            "\"scene_result\":\"project-normalized-direct-slice-preflight\","
            "\"native_scene_complete\":false,"
            "\"cells\":" +
            std::to_string(collisionScenePreflightContext->authoring.Cells().size()) +
            ",\"references\":" +
            std::to_string(authoringCounters.references) +
            ",\"direct_candidates\":" +
            std::to_string(authoringCounters.directCellCandidates) +
            ",\"physical_cell_buckets\":" +
            std::to_string(physicalCounters.cellBuckets) +
            ",\"assets\":" +
            std::to_string(authoringCounters.assets));
    }

    phases.Mark("index-records");
    std::map<Key, CellDefinition> cellDefinitions;
    std::map<Key, WorldspaceDefinition> worldspaceDefinitions;
    std::map<Key, ogc::GrassRecord> grassDefinitions;
    std::map<Key, std::vector<Key>> textureGrasses;
    std::size_t unresolvedGrassLinks = 0;
    for (const auto& winner : winners.value) {
        const auto& input = inputs[winner.pluginIndex];
        const auto& record = input.snapshot.Index().records[winner.recordIndex];
        if (winner.deleted || record.type != kWorldspace) {
            continue;
        }
        const auto payload = ogc::ReadRecordPayload(input.snapshot.Bytes(), record);
        if (!payload) {
            EmitError(input.path.string() + ": " + payload.error);
            return EXIT_FAILURE;
        }
        const auto worldspace = ogc::DecodeWorldspaceRecord(
            payload.bytes,
            record);
        if (!worldspace) {
            EmitError(input.path.string() + ": " + worldspace.error);
            return EXIT_FAILURE;
        }
        WorldspaceDefinition definition{};
        if (worldspace.value.parent) {
            const auto parent = resolver.value.ResolveReference(
                winner.pluginIndex,
                worldspace.value.parent->worldspaceFormId,
                ogc::OutOfRangeMasterPolicy::resolveToSource);
            if (!parent && worldspace.value.parent->flags == 0) {
                // A parent the world inherits nothing from (PNAM flags 0)
                // cannot change its land, water or grass. Report the broken
                // link and keep the world without a parent. Seen in
                // Gray Fox Cowl.esm (mannyGFL, WNAM 03200000 with two masters).
                Emit(
                    "\"event\":\"worldspace-parent-unresolved\",\"plugin\":" +
                    JsonString(input.snapshot.Header().name) +
                    ",\"worldspace\":" + JsonString(FormKeyText(winner.key)) +
                    ",\"editor_id\":" + JsonString(worldspace.value.editorId) +
                    ",\"raw_parent_form_id\":" +
                    std::to_string(worldspace.value.parent->worldspaceFormId) +
                    ",\"parent_flags\":0,\"policy\":\"ignored-no-inherited-data\"");
            }
            else if (!parent) {
                EmitError(
                    input.path.string() +
                    ": failed to resolve WRLD WNAM parent FormID");
                return EXIT_FAILURE;
            }
            else {
                definition.resolvedParent = std::move(parent.value);
            }
        }
        definition.record = std::move(worldspace.value);
        definition.source = ogc::SoulCairnSourceProvenance{
            ogc::NormalizePluginName(input.snapshot.Header().name),
            winner.pluginIndex,
            winner.recordIndex,
        };
        worldspaceDefinitions.insert_or_assign(
            MakeKey(winner.key), std::move(definition));
    }
    // ID 20483: follow the parent while it exists and PNAM bit 0x1
    // (kUseLandData) is set, then read that WRLD's DNAM land height. A missing
    // DNAM or an unresolved chain is reported, not defaulted.
    const auto resolveDefaultLandHeight =
        [&](const ogc::FormKey& start) -> std::optional<float> {
        auto current = MakeKey(start);
        for (std::size_t depth = 0; depth <= worldspaceDefinitions.size();
             ++depth) {
            const auto found = worldspaceDefinitions.find(current);
            if (found == worldspaceDefinitions.end()) {
                return std::nullopt;
            }
            const auto& record = found->second.record;
            if (record.parent && (record.parent->flags & 0x1u) != 0u) {
                if (!found->second.resolvedParent) {
                    return std::nullopt;
                }
                current = MakeKey(*found->second.resolvedParent);
                continue;
            }
            if (!record.landDefaults) {
                return std::nullopt;
            }
            return record.landDefaults->landHeight;
        }
        return std::nullopt;
    };
    std::atomic<std::size_t> missingHeightLandCells{};
    std::mutex missingHeightLandMutex;
    std::map<Key, std::pair<std::size_t, float>> missingHeightLandByWorld;
    std::atomic<std::size_t> missingHeightLandUnresolved{};
    for (const auto& winner : winners.value) {
        const auto& input = inputs[winner.pluginIndex];
        const auto& record = input.snapshot.Index().records[winner.recordIndex];
        if (!winner.deleted && record.type == kGrass) {
            const auto payload = ogc::ReadRecordPayload(input.snapshot.Bytes(), record);
            if (!payload) {
                EmitError(input.path.string() + ": " + payload.error);
                return EXIT_FAILURE;
            }
            const auto grass = ogc::DecodeGrassRecord(payload.bytes, record);
            if (!grass) {
                EmitError(input.path.string() + ": " + grass.error);
                return EXIT_FAILURE;
            }
            grassDefinitions.insert_or_assign(
                MakeKey(winner.key), std::move(grass.value));
        }
    }

    std::vector<ogc::BaseLandGrassDefinition> baseLandGrassDefinitions;
    if (compileBaseLand) {
        baseLandGrassDefinitions.reserve(grassDefinitions.size());
        for (const auto& [key, grass] : grassDefinitions) {
            const ogc::FormKey formKey{ key.first, key.second };
            const auto runtimeFormId =
                resolver.value.EncodeRuntimeFormId(formKey);
            if (!runtimeFormId) {
                EmitError(
                    "failed to encode GRAS runtime FormID for " +
                    FormKeyText(formKey) + ": " + runtimeFormId.error);
                return EXIT_FAILURE;
            }
            bool modelMissing = false;
            if (generateGrass) {
                // Only a model that resolves cleanly to "not found" is
                // skipped; invalid paths and read errors still fail below.
                const auto normalized =
                    ogc::NormalizeGrassModelVirtualPath(grass.model);
                if (normalized) {
                    const auto asset = ogc::ResolveGrassModelAsset(
                        normalized.path,
                        assetSources.sources);
                    if (asset.status == ogc::AssetReadStatus::notFound) {
                        modelMissing = true;
                        Emit(
                            "\"event\":\"missing-grass-model\",\"grass\":" +
                            JsonString(FormKeyText(formKey)) +
                            ",\"model_path\":" +
                            JsonString(normalized.path) +
                            ",\"policy\":\"skip-parameter\""
                            ",\"evidence\":\"engine-tested\"");
                    } else if (asset.status == ogc::AssetReadStatus::found &&
                        cli.skipUnreadableGrassModels) {
                        // A model the compiler cannot decode is skipped like
                        // a missing one when asked. That the engine also
                        // skips a NIF it cannot load is an inference, so the
                        // event says so.
                        const auto geometry =
                            ogc::DecodeSseGrassNifGeometry(asset.bytes);
                        if (!geometry) {
                            modelMissing = true;
                            std::string source = asset.provenance.sourceName;
                            for (const auto& specification : assetSources.specifications) {
                                if (specification.sourceName == asset.provenance.sourceName) {
                                    source = specification.path.string();
                                }
                            }
                            Emit(
                                "\"event\":\"unreadable-grass-model\",\"grass\":" +
                                JsonString(FormKeyText(formKey)) +
                                ",\"model_path\":" +
                                JsonString(normalized.path) +
                                ",\"source\":" + JsonString(source) +
                                ",\"bytes\":" + std::to_string(asset.bytes.size()) +
                                ",\"error\":" + JsonString(geometry.error) +
                                ",\"policy\":\"skip-parameter\""
                                ",\"evidence\":\"inference\"");
                        }
                    }
                }
            }
            baseLandGrassDefinitions.push_back(
                ogc::BaseLandGrassDefinition{
                    formKey,
                    &grass,
                    runtimeFormId.value,
                    modelMissing,
                });
        }
    }

    std::vector<Key> worldspaceNodeKeys;
    std::vector<ogc::WorldspaceWaterNode> worldspaceWaterNodes;
    std::map<Key, std::size_t> worldspaceNodeIndexes;
    worldspaceNodeKeys.reserve(worldspaceDefinitions.size());
    worldspaceWaterNodes.reserve(worldspaceDefinitions.size());
    for (const auto& [key, definition] : worldspaceDefinitions) {
        const auto index = worldspaceNodeKeys.size();
        worldspaceNodeKeys.push_back(key);
        worldspaceNodeIndexes.emplace(key, index);
        worldspaceWaterNodes.push_back(ogc::WorldspaceWaterNode{
            definition.record.landDefaults ?
                std::optional<float>(
                    definition.record.landDefaults->waterHeight) :
                std::nullopt,
            {},
            definition.record.parent ? definition.record.parent->flags :
                                       std::uint16_t{ 0 },
            definition.record.parent.has_value(),
        });
    }
    for (std::size_t index = 0; index < worldspaceNodeKeys.size(); ++index) {
        const auto& definition = worldspaceDefinitions.at(
            worldspaceNodeKeys[index]);
        if (!definition.resolvedParent) {
            continue;
        }
        const auto parent = worldspaceNodeIndexes.find(
            MakeKey(*definition.resolvedParent));
        if (parent != worldspaceNodeIndexes.end()) {
            worldspaceWaterNodes[index].parentIndex = parent->second;
        }
    }
    for (const auto& winner : winners.value) {
        const auto& input = inputs[winner.pluginIndex];
        const auto& record = input.snapshot.Index().records[winner.recordIndex];
        if (winner.deleted || record.type != kLandscapeTexture) {
            continue;
        }
        const auto payload = ogc::ReadRecordPayload(input.snapshot.Bytes(), record);
        if (!payload) {
            EmitError(input.path.string() + ": " + payload.error);
            return EXIT_FAILURE;
        }
        const auto texture = ogc::DecodeLandscapeTextureRecord(
            payload.bytes,
            record);
        if (!texture) {
            EmitError(input.path.string() + ": " + texture.error);
            return EXIT_FAILURE;
        }
        auto& resolvedGrasses = textureGrasses[MakeKey(winner.key)];
        for (const auto rawGrass : texture.value.grasses) {
            const auto grass = resolver.value.ResolveReference(
                winner.pluginIndex,
                rawGrass,
                ogc::OutOfRangeMasterPolicy::resolveToSource);
            if (!grass) {
                EmitError(input.path.string() + ": failed to resolve LTEX GNAM: " +
                    grass.error);
                return EXIT_FAILURE;
            }
            if (!grass.value ||
                !grassDefinitions.contains(MakeKey(*grass.value))) {
                ++unresolvedGrassLinks;
                continue;
            }
            resolvedGrasses.push_back(MakeKey(*grass.value));
        }
    }

    std::vector<ogc::GrassGeometryMetadata> resolvedGeometry;
    std::unique_ptr<ogc::CgidOutputRun> outputRun;

    for (const auto& winner : winners.value) {
        const auto& input = inputs[winner.pluginIndex];
        const auto& record = input.snapshot.Index().records[winner.recordIndex];
        if (winner.deleted || record.type != kCell) {
            continue;
        }
        const auto payload = ogc::ReadRecordPayload(input.snapshot.Bytes(), record);
        if (!payload) {
            EmitError(input.path.string() + ": " + payload.error);
            return EXIT_FAILURE;
        }
        const auto cell = ogc::DecodeCellRecord(payload.bytes, record);
        if (!cell) {
            EmitError(input.path.string() + ": " + cell.error);
            return EXIT_FAILURE;
        }
        if (cell.value.coordinates) {
            cellDefinitions.insert_or_assign(
                MakeKey(winner.key),
                CellDefinition{
                    std::move(cell.value),
                    ogc::SoulCairnSourceProvenance{
                        ogc::NormalizePluginName(input.snapshot.Header().name),
                        winner.pluginIndex,
                        winner.recordIndex,
                    },
                });
        }
    }

    std::vector<ogc::SoulCairnRuntimeInitializationContext>
        soulCairnInitializationContexts;
    soulCairnInitializationContexts.reserve(
        kMaxSoulCairnInitializationContexts);
    std::vector<CellJob> jobs;
    jobs.reserve(cellDefinitions.size());
    std::size_t missingCellCoordinates = 0;
    std::size_t missingContextReferences = 0;
    std::size_t landscapeCount = 0;
    // Copies a placement's status, counters and per-type summaries into its
    // job. Returns false if the payload size overflows.
    const auto applyPlacementSummary =
        [&](CellJob& job, const ogc::BaseLandCompileResult& placement) {
            job.placementStatus = std::string(
                BaseLandCompileStatusText(placement.status));
            job.placementError = placement.error;
            job.placementTypes = placement.encounteredGrasses.size();
            job.placementParameterBatches = placement.parameterBatches.size();
            job.placementCandidates = placement.counters.candidatesTested;
            job.placementDensityPasses =
                placement.counters.candidatesPassingDensity;
            job.placementWaterRejected = placement.counters.waterRejected;
            job.placementSlopeRejected = placement.counters.slopeRejected;
            job.placementSceneQueries = placement.counters.sceneQueries;
            job.placementSceneAcceptedUnchanged =
                placement.counters.sceneAcceptedUnchanged;
            job.placementSceneRejected = placement.counters.sceneRejected;
            job.placementSceneRelocated = placement.counters.sceneRelocated;
            job.placementSceneUnsupported =
                placement.counters.sceneUnsupported;
            job.placementSceneErrors = placement.counters.sceneErrors;
            job.placementInstances = placement.counters.acceptedInstances;
            constexpr std::uint64_t kPackedInstanceBytes =
                ogc::kGrassInstanceHalfwordStride * sizeof(std::uint16_t);
            if (job.placementInstances >
                (std::numeric_limits<std::uint64_t>::max)() /
                    kPackedInstanceBytes) {
                return false;
            }
            job.placementPayloadBytes =
                job.placementInstances * kPackedInstanceBytes;
            job.placementTypeSummaries.clear();
            job.placementTypeSummaries.reserve(
                placement.encounteredGrasses.size());
            for (const auto& encountered : placement.encounteredGrasses) {
                PlacementTypeSummary summary{
                    encountered.key,
                    encountered.runtimeFormId,
                    {},
                    ogc::kPackedWordsFnv1a64Offset,
                };
                for (const auto& batch : placement.parameterBatches) {
                    if (batch.grass == encountered.key &&
                        batch.quadrant < summary.quadrantInstances.size()) {
                        summary.quadrantInstances[batch.quadrant] +=
                            batch.packedWords.size() /
                            ogc::kGrassInstanceHalfwordStride;
                        summary.packedDigest = ogc::UpdatePackedWordsFnv1a64(
                            summary.packedDigest,
                            batch.packedWords);
                    }
                }
                job.placementTypeSummaries.push_back(std::move(summary));
            }
            if (generateGrass && !placement) {
                job.assemblyStatus = "blocked-placement";
                job.assemblyError = placement.error;
            }
            return true;
        };
    // Places one engine-matching cell, with the replayed rejections if any.
    // Neighbour LANDs for candidates that NGIO's reject bug moves into
    // another cell. OGC_NEIGHBOR_SURFACE=0 disables it (research).
    // Indexes positions in `jobs`; Reset() whenever `jobs` is reordered
    // or replaced.
    struct NeighborCache
    {
        std::mutex mutex;
        bool indexed{};
        std::map<std::tuple<std::string, std::int32_t, std::int32_t>, std::size_t>
            jobByCell;
        std::map<std::size_t, std::unique_ptr<ogc::LandscapeRecord>> decoded;

        void Reset()
        {
            const std::scoped_lock lock(mutex);
            indexed = false;
            jobByCell.clear();
            decoded.clear();
        }
    };
    NeighborCache neighborCache;
    const bool neighborSurfaces = [] {
        const char* text = std::getenv("OGC_NEIGHBOR_SURFACE");
        return text == nullptr || std::string_view(text) != "0";
    }();
    const auto neighborLandscape = [&](const CellJob& owner,
                                       const std::array<std::int32_t, 2>& cell)
        -> const ogc::LandscapeRecord* {
        const std::scoped_lock lock(neighborCache.mutex);
        if (!neighborCache.indexed) {
            for (std::size_t index = 0; index < jobs.size(); ++index) {
                neighborCache.jobByCell.emplace(
                    std::make_tuple(
                        jobs[index].worldspaceEditorId,
                        jobs[index].coordinates[0],
                        jobs[index].coordinates[1]),
                    index);
            }
            neighborCache.indexed = true;
        }
        const auto found = neighborCache.jobByCell.find(
            std::make_tuple(owner.worldspaceEditorId, cell[0], cell[1]));
        if (found == neighborCache.jobByCell.end()) {
            return nullptr;
        }
        // Only a neighbour first loaded by the same NGIO visit counts. One
        // that an earlier visit loaded is attached by now, and the TES
        // lookup (0x14019FFC0) accepts only cell states 3-7 (Inference:
        // attached is 8). Measured on two engine runs; the square around the
        // load centre loses about 3% of stable leaves.
        const auto& neighborJob = jobs[found->second];
        if (!owner.ngioLoadCenter || !neighborJob.ngioLoadCenter ||
            *owner.ngioLoadCenter != *neighborJob.ngioLoadCenter) {
            return nullptr;
        }
        auto& slot = neighborCache.decoded[found->second];
        if (slot) {
            return slot.get();
        }
        const auto& job = jobs[found->second];
        if (job.soulCairnInitializationIndex != kNoSoulCairnInitialization) {
            return nullptr;
        }
        const auto& input = inputs[job.winningPluginIndex];
        const auto& record =
            input.snapshot.Index().records[job.winningRecordIndex];
        const auto payload =
            ogc::ReadRecordPayload(input.snapshot.Bytes(), record);
        if (!payload) {
            return nullptr;
        }
        auto landscape = ogc::DecodeLandscapeRecord(payload.bytes, record);
        if (!landscape) {
            return nullptr;
        }
        if (job.missingHeightLandDefault &&
            !ogc::ApplyMissingHeightLandInitialization(
                landscape.value,
                *job.missingHeightLandDefault)) {
            return nullptr;
        }
        slot = std::make_unique<ogc::LandscapeRecord>(
            std::move(landscape.value));
        return slot.get();
    };

    // --mode object-aware: the Match NGIO scene (ADR-0126), built after the
    // NGIO schedule. Worldspace editor id -> scene worldspace.
    ogc::NgioWorldBuildResult objectScene;
    std::map<std::string, std::uint32_t> objectWorldOf;
    ogc::NgioCapsuleSettings objectCapsule;
    ogc::NgioFormList objectIgnoredGrass;
    std::vector<std::uint8_t> objectIgnoredInstances;
    std::vector<std::uint8_t> objectCliffInstances;
    // Research: one radius per engine launch (OGC_NGIO_LAUNCH_CENTRES,
    // OGC_NGIO_LAUNCH_RADII), keyed by each job's NGIO load centre.
    std::map<std::tuple<std::string, std::int32_t, std::int32_t>, int> objectLaunchOfCentre;
    std::map<std::string, int> objectLaunchOfWorld;
    std::vector<float> objectLaunchRadii;
    std::vector<Key> objectWorldVisitOrder;
    // Per NGIO process (split by --ngio-restart-after): the derived radius,
    // and each visit's process.
    std::vector<float> objectLaunchRadius;
    std::map<std::tuple<Key, std::int32_t, std::int32_t>, std::size_t> objectVisitLaunch;
    std::map<Key, std::size_t> objectWorldFirstLaunch;
    std::map<Key, std::size_t> objectScheduleOf;
    std::atomic<std::uint64_t> objectChecks{ 0 };
    std::atomic<std::uint64_t> objectRejections{ 0 };
    std::atomic<std::uint64_t> objectCliffRelocations{ 0 };
    if (cli.objectAware && rejectionReplay) {
        EmitError("--mode object-aware and --replay-ngio-rejections are exclusive");
        return EXIT_FAILURE;
    }
    // Per replayed cell: worldspace, x, y, consumed, expected. Written to
    // OGC_REPLAY_STATUS_FILE when set (research only).
    std::mutex replayStatusMutex;
    std::vector<std::string> replayStatus;
    const auto placeEngineCell = [&](
                                     const auto& job,
                                     const auto& landscapeRecord,
                                     std::optional<float>* firstRadius = nullptr) {
        if (objectScene.world) {
            const ogc::GrassSceneCellIdentity identity{
                job.worldspace,
                job.cell,
                job.coordinates,
            };
            std::optional<std::uint32_t> sceneWorld;
            if (const auto found = objectWorldOf.find(job.worldspaceEditorId);
                found != objectWorldOf.end()) {
                sceneWorld = found->second;
            }
            auto capsule = objectCapsule;
            if (firstRadius) {
                capsule.audit = false;  // the radius search is not a placement
            }
            if (!objectLaunchRadius.empty() && !firstRadius) {
                std::optional<std::size_t> launch;
                if (job.ngioLoadCenter) {
                    const auto found = objectVisitLaunch.find(std::make_tuple(
                        MakeKey(job.worldspace), (*job.ngioLoadCenter)[0], (*job.ngioLoadCenter)[1]));
                    if (found != objectVisitLaunch.end()) launch = found->second;
                }
                if (!launch) {
                    const auto found = objectWorldFirstLaunch.find(MakeKey(job.worldspace));
                    if (found != objectWorldFirstLaunch.end()) launch = found->second;
                }
                if (launch && *launch < objectLaunchRadius.size()) {
                    capsule.radius = objectLaunchRadius[*launch];
                }
            }
            if (!objectLaunchRadii.empty()) {
                int launch = 0;
                if (job.ngioLoadCenter) {
                    const auto found = objectLaunchOfCentre.find(std::make_tuple(
                        job.worldspaceEditorId,
                        (*job.ngioLoadCenter)[0],
                        (*job.ngioLoadCenter)[1]));
                    if (found != objectLaunchOfCentre.end()) {
                        launch = found->second;
                    }
                }
                if (launch == 0) {
                    const auto found = objectLaunchOfWorld.find(job.worldspaceEditorId);
                    if (found != objectLaunchOfWorld.end()) {
                        launch = found->second;
                    }
                }
                if (launch >= 1 && static_cast<std::size_t>(launch) <= objectLaunchRadii.size()) {
                    capsule.radius = objectLaunchRadii[static_cast<std::size_t>(launch - 1)];
                }
            }
            if (std::getenv("OGC_NGIO_PRESENCE") == nullptr ||
                std::string_view(std::getenv("OGC_NGIO_PRESENCE")) != "all") {
                capsule.loadCentre = job.ngioLoadCenter;
            }
            const ogc::NgioWorldSceneQuery query(
                *objectScene.world, sceneWorld, capsule, identity);
            auto settings = compileSettings;
            settings.sceneQueryPolicy = ogc::GrassSceneQueryPolicy::requireQuery;
            const ogc::NeighborLandscapeProvider neighbors =
                [&](const std::array<std::int32_t, 2>& cell) {
                    return neighborLandscape(job, cell);
                };
            auto placed = ogc::CompileBaseLandCell(
                ogc::LandscapeSurfaceCellView{
                    job.coordinates,
                    &landscapeRecord,
                },
                job.effectiveGrassLinks,
                baseLandGrassDefinitions,
                job.waterResolution,
                settings,
                &query,
                &identity,
                neighborSurfaces ? &neighbors : nullptr);
            objectChecks += query.Checks();
            objectRejections += query.Rejections();
            objectCliffRelocations += query.CliffRelocations();
            if (firstRadius) {
                *firstRadius = query.FirstCandidateRadius();
            }
            return placed;
        }
        if (!rejectionReplay) {
            return ogc::CompileBaseLandCell(
                ogc::LandscapeSurfaceCellView{
                    job.coordinates,
                    &landscapeRecord,
                },
                job.effectiveGrassLinks,
                baseLandGrassDefinitions,
                job.waterResolution,
                compileSettings);
        }
        const ogc::GrassSceneCellIdentity identity{
            job.worldspace,
            job.cell,
            job.coordinates,
        };
        const auto runtimeCell = resolver.value.EncodeRuntimeFormId(job.cell);
        const ogc::SceneRejectionReplayQuery query(
            *rejectionReplay,
            identity,
            job.worldspaceEditorId,
            runtimeCell ? runtimeCell.value : 0u);
        auto settings = compileSettings;
        settings.sceneQueryPolicy = ogc::GrassSceneQueryPolicy::requireQuery;
        const ogc::NeighborLandscapeProvider neighbors =
            [&](const std::array<std::int32_t, 2>& cell) {
                return neighborLandscape(job, cell);
            };
        auto placed = ogc::CompileBaseLandCell(
            ogc::LandscapeSurfaceCellView{
                job.coordinates,
                &landscapeRecord,
            },
            job.effectiveGrassLinks,
            baseLandGrassDefinitions,
            job.waterResolution,
            settings,
            &query,
            &identity,
            neighborSurfaces ? &neighbors : nullptr);
        if (query.Expected() != 0) {
            const std::scoped_lock lock(replayStatusMutex);
            replayStatus.push_back(
                job.worldspaceEditorId + '\t' +
                std::to_string(job.coordinates[0]) + '\t' +
                std::to_string(job.coordinates[1]) + '\t' +
                std::to_string(query.Consumed()) + '\t' +
                std::to_string(query.Expected()) + '\t' +
                std::to_string(placed.counters.ngioCorruptedNearCandidates) +
                '\t' +
                std::to_string(placed.counters.ngioCorruptedDiscarded) +
                '\t' + RuntimeCellHex(runtimeCell ? runtimeCell.value : 0u) +
                '\t' +
                std::to_string(placed.counters.ngioCorruptedNeighborSurfaces) +
                '\t' +
                std::to_string(placed.counters.ngioCorruptedNeighborPlaced));
        }
        return placed;
    };
    // Without collision preflight, placement needs only the job's own inputs,
    // so it runs after the loop, in parallel.
    const bool deferPlacement = compileBaseLand && !collisionScenePreflight;
    phases.Mark("plan-cells");
    const auto planningStarted = std::chrono::steady_clock::now();
    double slowestLandSeconds = -1.0;
    std::size_t slowestLand = 0;
    for (std::size_t position = 0; position < winners.value.size(); ++position) {
        const auto& winner = winners.value[position];
        const auto& input = inputs[winner.pluginIndex];
        const auto& record = input.snapshot.Index().records[winner.recordIndex];
        if (!winner.deleted && record.type == kLandscape) {
            const SlowestTimer landTimer{ slowestLandSeconds, slowestLand, position };
            ++landscapeCount;
            const auto payload = ogc::ReadRecordPayload(input.snapshot.Bytes(), record);
            if (!payload) {
                EmitError(input.path.string() + ": " + payload.error);
                return EXIT_FAILURE;
            }
            auto landscape = ogc::DecodeLandscapeRecord(
                payload.bytes,
                record);
            if (!landscape) {
                EmitError(input.path.string() + ": " + landscape.error);
                return EXIT_FAILURE;
            }
            const auto effectiveTextures =
                ogc::BuildEffectiveLandscapeTextureLayout(landscape.value);
            if (!effectiveTextures) {
                EmitError(input.path.string() + ": " + effectiveTextures.error);
                return EXIT_FAILURE;
            }
            const auto alphaPlane =
                ogc::ExpandLandscapeAlphaPlane(landscape.value);
            if (!alphaPlane) {
                EmitError(input.path.string() + ": " + alphaPlane.error);
                return EXIT_FAILURE;
            }
            const auto worldspace = resolver.value.ResolveReference(
                winner.pluginIndex,
                landscape.value.worldspaceFormId,
                ogc::OutOfRangeMasterPolicy::resolveToSource);
            const auto cell = resolver.value.ResolveReference(
                winner.pluginIndex,
                landscape.value.cellFormId,
                ogc::OutOfRangeMasterPolicy::resolveToSource);
            if (!worldspace || !cell) {
                EmitError(input.path.string() + ": failed to resolve LAND context");
                return EXIT_FAILURE;
            }
            if (!worldspace.value || !cell.value) {
                ++missingContextReferences;
                Emit(
                    "\"event\":\"landscape-failure\",\"landscape\":" +
                    JsonString(FormKeyText(winner.key)) +
                    ",\"status\":\"missing-context-reference\","
                    "\"error\":\"winning LAND has an unresolved WRLD or CELL reference\"");
            } else {
                std::set<Key> cellGrassTypes;
                ogc::EffectiveLandscapeGrassLinks effectiveGrassLinks{};
                std::size_t grassTextureLayers = 0;
                std::size_t grassLinks = 0;
                std::size_t unresolvedTextureLayers = 0;
                std::set<Key> unresolvedTextureKeys;
                std::size_t effectiveTextureSlots = 0;
                std::string textureResolutionError;
                const auto resolveTexture = [&]
                    (const std::optional<ogc::LandscapeLayer>& layer,
                     std::optional<ogc::ResolvedGrassLinks>& destination) {
                    if (!layer) {
                        return true;
                    }
                    ++effectiveTextureSlots;
                    const auto texture = resolver.value.ResolveReference(
                        winner.pluginIndex,
                        layer->textureFormId,
                ogc::OutOfRangeMasterPolicy::resolveToSource);
                    if (!texture) {
                        textureResolutionError =
                            "failed to resolve LAND texture layer";
                        return false;
                    }
                    if (!texture.value) {
                        return true;
                    }
                    const auto found = textureGrasses.find(
                        MakeKey(*texture.value));
                    if (found == textureGrasses.end()) {
                        ++unresolvedTextureLayers;
                        unresolvedTextureKeys.insert(MakeKey(*texture.value));
                        return true;
                    }
                    destination.emplace();
                    if (!found->second.empty()) {
                        ++grassTextureLayers;
                        grassLinks += found->second.size();
                        destination->reserve(found->second.size());
                        for (const auto& key : found->second) {
                            destination->push_back(ogc::FormKey{
                                key.first,
                                key.second,
                            });
                        }
                    }
                    return true;
                };
                bool texturesResolved = true;
                for (std::size_t quadrant = 0;
                     quadrant < ogc::kLandscapeQuadrantCount;
                     ++quadrant) {
                    texturesResolved = resolveTexture(
                        effectiveTextures.value.baseTextures[quadrant],
                        effectiveGrassLinks.baseTextures[quadrant]) &&
                        texturesResolved;
                    for (std::size_t slot = 0;
                         slot < ogc::kLandscapeAlphaLayerCount;
                         ++slot) {
                        texturesResolved = resolveTexture(
                            effectiveTextures.value.alphaTextures[quadrant][slot],
                            effectiveGrassLinks.alphaTextures[quadrant][slot]) &&
                            texturesResolved;
                    }
                }
                if (!texturesResolved) {
                    EmitError(
                        input.path.string() + ": " + textureResolutionError);
                    return EXIT_FAILURE;
                }
                const auto cellDefinition = cellDefinitions.find(
                    MakeKey(*cell.value));
                if (cellDefinition == cellDefinitions.end() ||
                    !cellDefinition->second.record.coordinates) {
                    ++missingCellCoordinates;
                    Emit(
                        "\"event\":\"landscape-failure\",\"landscape\":" +
                        JsonString(FormKeyText(winner.key)) +
                        ",\"cell\":" +
                        JsonString(FormKeyText(*cell.value)) +
                        ",\"status\":\"missing-cell-coordinates\","
                        "\"error\":\"winning LAND CELL has no usable XCLC coordinates\"");
                } else {
                    const auto anchors = ogc::BuildGrassPatchAnchors(
                        *cellDefinition->second.record.coordinates,
                        1,
                        128);
                    if (!anchors) {
                        EmitError(
                            input.path.string() +
                            ": failed to construct captured inset-one grass anchors");
                        return EXIT_FAILURE;
                    }
                    std::size_t activeAnchorTextureSlots = 0;
                    std::size_t inactiveAlphaAnchorTextureSlots = 0;
                    std::size_t inactiveAlphaAnchorLinks = 0;
                    std::size_t selectedAnchorGrassLinks = 0;
                    std::size_t perTextureCappedAnchorLinks = 0;
                    std::size_t totalCappedAnchorLinks = 0;
                    for (const auto& anchor : *anchors) {
                        const auto selection =
                            ogc::SelectLandscapeGrassLinksForAnchor(
                                effectiveGrassLinks,
                                alphaPlane.value,
                                anchor.quadrant,
                                anchor.landscapePosition,
                                compileSettings.maxGrassTypesPerTexture);
                        if (!selection) {
                            EmitError(
                                input.path.string() + ": " + selection.error);
                            return EXIT_FAILURE;
                        }
                        activeAnchorTextureSlots +=
                            selection.value.activeTextureSlots;
                        inactiveAlphaAnchorTextureSlots +=
                            selection.value.inactiveAlphaTextureSlots;
                        inactiveAlphaAnchorLinks +=
                            selection.value.inactiveAlphaLinks;
                        selectedAnchorGrassLinks +=
                            selection.value.parameters.size();
                        perTextureCappedAnchorLinks +=
                            selection.value.perTextureCappedLinks;
                        totalCappedAnchorLinks +=
                            selection.value.totalCappedLinks;
                        for (const auto& parameter :
                             selection.value.parameters) {
                            cellGrassTypes.insert(MakeKey(parameter.grass));
                        }
                    }
                    std::string worldspaceEditorId;
                    std::optional<std::uint8_t> rawWorldspaceFlags;
                    std::optional<float> worldspaceDefaultWaterHeight;
                    std::optional<std::uint32_t> rawWorldspaceParentFormId;
                    std::optional<std::uint16_t> rawWorldspaceParentFlags;
                    std::optional<ogc::FormKey> resolvedWorldspaceParent;
                    const auto worldspaceDefinition =
                        worldspaceDefinitions.find(MakeKey(*worldspace.value));
                    if (worldspaceDefinition != worldspaceDefinitions.end()) {
                        worldspaceEditorId =
                            worldspaceDefinition->second.record.editorId;
                        rawWorldspaceFlags =
                            worldspaceDefinition->second.record.flags;
                        if (worldspaceDefinition->second.record.landDefaults) {
                            worldspaceDefaultWaterHeight =
                                worldspaceDefinition->second.record.landDefaults
                                    ->waterHeight;
                        }
                        if (worldspaceDefinition->second.record.parent) {
                            rawWorldspaceParentFormId =
                                worldspaceDefinition->second.record.parent
                                    ->worldspaceFormId;
                            rawWorldspaceParentFlags =
                                worldspaceDefinition->second.record.parent
                                    ->flags;
                        }
                        resolvedWorldspaceParent =
                            worldspaceDefinition->second.resolvedParent;
                    }
                    std::optional<std::uint8_t>
                        soulCairnInitializationIndex;
                    if (worldspaceDefinition != worldspaceDefinitions.end()) {
                        const auto soulCairnInitialization =
                            BuildSoulCairnInitializationContext(
                                winner.key,
                                landscape.value,
                                winner.pluginIndex,
                                winner.recordIndex,
                                input.snapshot.Header().name,
                                *worldspace.value,
                                worldspaceDefinition->second,
                                *cell.value,
                                cellDefinition->second,
                                *cellDefinition->second.record.coordinates,
                                landscape.value.layers.size());
                        if (soulCairnInitialization) {
                            soulCairnInitializationIndex =
                                StoreSoulCairnInitializationContext(
                                    soulCairnInitializationContexts,
                                    *soulCairnInitialization);
                            if (soulCairnInitializationIndex) {
                                auto& storedContext =
                                    soulCairnInitializationContexts[
                                        *soulCairnInitializationIndex];
                                if (!ogc::ApplyConfirmedSoulCairnRuntimeInitialization(
                                        landscape.value,
                                        storedContext)) {
                                    soulCairnInitializationContexts.pop_back();
                                    soulCairnInitializationIndex.reset();
                                }
                            }
                        }
                    }
                    std::optional<float> missingHeightLandDefault;
                    if (!soulCairnInitializationIndex &&
                        !landscape.value.heightOffset &&
                        !landscape.value.heightDeltas &&
                        (landscape.value.flags & 0x1u) == 0u) {
                        const auto defaultHeight =
                            resolveDefaultLandHeight(*worldspace.value);
                        if (defaultHeight &&
                            ogc::ApplyMissingHeightLandInitialization(
                                landscape.value,
                                *defaultHeight)) {
                            missingHeightLandDefault = *defaultHeight;
                            ++missingHeightLandCells;
                            const std::lock_guard lock(missingHeightLandMutex);
                            auto& world = missingHeightLandByWorld[
                                MakeKey(*worldspace.value)];
                            ++world.first;
                            world.second = *defaultHeight;
                        } else {
                            ++missingHeightLandUnresolved;
                        }
                    }
                    std::optional<std::size_t> worldspaceIndex;
                    const auto indexedWorldspace = worldspaceNodeIndexes.find(
                        MakeKey(*worldspace.value));
                    if (indexedWorldspace != worldspaceNodeIndexes.end()) {
                        worldspaceIndex = indexedWorldspace->second;
                    }
                    const auto waterResolution =
                        ogc::ResolveExteriorCellWater(
                            cellDefinition->second.record.flags,
                            cellDefinition->second.record.waterLevel,
                            worldspaceWaterNodes,
                            worldspaceIndex);
                    std::optional<ogc::FormKey> waterSourceWorldspace;
                    if (waterResolution.sourceWorldspaceIndex &&
                        *waterResolution.sourceWorldspaceIndex <
                            worldspaceNodeKeys.size()) {
                        const auto& source = worldspaceNodeKeys[
                            *waterResolution.sourceWorldspaceIndex];
                        waterSourceWorldspace = ogc::FormKey{
                            source.first,
                            source.second,
                        };
                    }

                    std::optional<ogc::BaseLandCompileResult> placement;
                    if (compileBaseLand && !deferPlacement) {
                        placement = ogc::CompileBaseLandCell(
                            ogc::LandscapeSurfaceCellView{
                                *cellDefinition->second.record.coordinates,
                                &landscape.value,
                            },
                            effectiveGrassLinks,
                            baseLandGrassDefinitions,
                            waterResolution,
                            compileSettings);
                    }

                    CellJob job{};
                    job.worldspace = *worldspace.value;
                    job.cell = *cell.value;
                    job.landscape = winner.key;
                    job.winningPluginIndex = winner.pluginIndex;
                    job.winningRecordIndex = winner.recordIndex;
                    if (soulCairnInitializationIndex) {
                        job.soulCairnInitializationIndex =
                            *soulCairnInitializationIndex;
                    }
                    job.missingHeightLandDefault = missingHeightLandDefault;
                    job.coordinates = *cellDefinition->second.record.coordinates;
                    job.worldspaceEditorId = std::move(worldspaceEditorId);
                    job.rawWorldspaceFlags = rawWorldspaceFlags;
                    job.cellFlags = cellDefinition->second.record.flags;
                    job.cellWaterLevel = cellDefinition->second.record.waterLevel;
                    job.worldspaceDefaultWaterHeight =
                        worldspaceDefaultWaterHeight;
                    job.rawWorldspaceParentFormId =
                        rawWorldspaceParentFormId;
                    job.rawWorldspaceParentFlags = rawWorldspaceParentFlags;
                    job.resolvedWorldspaceParent =
                        std::move(resolvedWorldspaceParent);
                    job.waterResolution = waterResolution;
                    job.waterSourceWorldspace =
                        std::move(waterSourceWorldspace);
                    job.layerCount = landscape.value.layers.size();
                    job.hasHeights = landscape.value.heightDeltas.has_value();
                    job.hasNormals = landscape.value.normals.has_value();
                    job.hasColors = landscape.value.colors.has_value();
                    job.grassTextureLayers = grassTextureLayers;
                    job.grassTypes = cellGrassTypes.size();
                    job.grassLinks = grassLinks;
                    job.unresolvedTextureLayers = unresolvedTextureLayers;
                    for (const auto& [plugin, localId] :
                         unresolvedTextureKeys) {
                        job.unresolvedTextureKeys.push_back(
                            ogc::FormKey{ plugin, localId });
                    }
                    job.effectiveTextureSlots = effectiveTextureSlots;
                    job.overwrittenBaseLayers =
                        effectiveTextures.value.overwrittenBaseLayers;
                    job.overwrittenAlphaLayers =
                        effectiveTextures.value.overwrittenAlphaLayers;
                    job.grassAnchors = anchors->size();
                    job.activeAnchorTextureSlots = activeAnchorTextureSlots;
                    job.inactiveAlphaAnchorTextureSlots =
                        inactiveAlphaAnchorTextureSlots;
                    job.inactiveAlphaAnchorLinks = inactiveAlphaAnchorLinks;
                    job.selectedAnchorGrassLinks = selectedAnchorGrassLinks;
                    job.perTextureCappedAnchorLinks =
                        perTextureCappedAnchorLinks;
                    job.totalCappedAnchorLinks = totalCappedAnchorLinks;
                    job.placementDeferred = deferPlacement;
                    if (placement && !applyPlacementSummary(job, *placement)) {
                        EmitError("logical placement payload size overflowed");
                        return EXIT_FAILURE;
                    }
                    job.effectiveGrassLinks = std::move(effectiveGrassLinks);
                    if (collisionScenePreflight) {
                        const ogc::GrassSceneCellIdentity identity{
                            job.worldspace,
                            job.cell,
                            job.coordinates,
                        };
                        const auto collision =
                            ogc::BuildCollisionScenePreflightCellSnapshot(
                                *collisionScenePreflightContext,
                                identity);
                        const auto& collisionSummary = collision.summary;
                        job.collisionSceneStatus = std::string(
                            CollisionScenePreflightStatusText(
                                collisionSummary.status));
                        job.collisionSceneReferenceStatus = std::string(
                            CollisionSceneReferenceStatusText(
                                collisionSummary.referenceStatus));
                        job.collisionSceneError = collisionSummary.error;
                        job.collisionSceneReferences =
                            collisionSummary.counters.references;
                        job.collisionSceneExcludedNonDirectReferences =
                            collisionSummary.counters.excludedNonDirectReferences;
                        job.collisionSceneDirectCandidates =
                            collisionSummary.counters.directCandidates;
                        job.collisionSceneNormalizedReferences =
                            collisionSummary.counters.normalizedReferences;
                        job.collisionSceneTriangles =
                            collisionSummary.counters.triangles;
                        job.collisionSceneBodies = collisionSummary.bodies;
                        job.collisionSceneRetainedBytes =
                            collisionSummary.retainedBytes;
                        job.collisionSceneUnresolvedBlockers =
                            static_cast<std::uint32_t>(
                                collisionSummary.unresolvedPhysicalBlockers);
                        job.collisionSceneNativeComplete =
                            collisionSummary.nativeSceneComplete;
                        job.collisionSceneProviderReady =
                            collisionSummary.providerReady &&
                            collision.snapshot.has_value();
                        job.collisionSceneProviderSceneCount =
                            job.collisionSceneProviderReady ?
                            collisionSummary.providerSceneCount : 0u;
                        job.collisionSceneProviderQueryWorkspace =
                            job.collisionSceneProviderReady ?
                            collisionSummary.providerQueryHitWorkspace : 0u;
                        if (collisionRayPlacementPreflight) {
                            const auto projectPlacement =
                                [&](const ogc::BaseLandCompileResult& value) {
                                    job.collisionRayPlacementCandidates =
                                        value.counters.candidatesTested;
                                    job.collisionRayPlacementSceneQueries =
                                        value.counters.sceneQueries;
                                    job.collisionRayPlacementAcceptedUnchanged =
                                        value.counters.sceneAcceptedUnchanged;
                                    job.collisionRayPlacementAcceptedInstances =
                                        value.counters.acceptedInstances;
                                    job.collisionRayPlacementRejected =
                                        value.counters.sceneRejected;
                                    job.collisionRayPlacementRelocated =
                                        value.counters.sceneRelocated;
                                    job.collisionRayPlacementUnsupported =
                                        value.counters.sceneUnsupported;
                                    job.collisionRayPlacementErrors =
                                        value.counters.sceneErrors;
                                    job.collisionRayPlacementStatus =
                                        std::string(BaseLandCompileStatusText(
                                            value.status));
                                    job.collisionRayPlacementError = value.error;
                            };
                            if (!job.collisionSceneProviderReady) {
                                job.collisionRayPlacementStatus =
                                    std::string(
                                        CollisionRayPlacementUnavailableStatus(
                                            job.collisionSceneStatus,
                                            job.collisionSceneReferenceStatus));
                                job.collisionRayPlacementError =
                                    job.collisionSceneError.empty() ?
                                    "collision provider is not ready" :
                                    job.collisionSceneError;
                            } else if (!placement || !*placement) {
                                job.collisionRayPlacementStatus = "blocked";
                                job.collisionRayPlacementError =
                                    placement ? placement->error :
                                    "terrain-only baseline placement is unavailable";
                            } else {
                                const ogc::GrassSceneCellIdentity queryIdentity{
                                    job.worldspace,
                                    job.cell,
                                    job.coordinates,
                                };
                                ogc::NgioCollisionSceneQuery query(
                                    queryIdentity,
                                    queryIdentity,
                                    collision.snapshot->Provider(),
                                    collisionRaySettings);
                                const auto collisionPlacement =
                                    ogc::CompileBaseLandCell(
                                        ogc::LandscapeSurfaceCellView{
                                            job.coordinates,
                                            &landscape.value,
                                        },
                                        job.effectiveGrassLinks,
                                        baseLandGrassDefinitions,
                                        job.waterResolution,
                                        [&]() {
                                            auto settings = compileSettings;
                                            settings.sceneQueryPolicy =
                                                ogc::GrassSceneQueryPolicy::requireQuery;
                                            return settings;
                                        }(),
                                        &query,
                                        &queryIdentity);
                                job.collisionRayPlacementRan = true;
                                projectPlacement(collisionPlacement);
                                if (collisionPlacement && *placement) {
                                    const auto baseline =
                                        placement->counters.acceptedInstances;
                                    const auto queried =
                                        collisionPlacement.counters.acceptedInstances;
                                    if (baseline <= static_cast<std::uint64_t>(
                                            (std::numeric_limits<std::int64_t>::max)()) &&
                                        queried <= static_cast<std::uint64_t>(
                                            (std::numeric_limits<std::int64_t>::max)())) {
                                        job.collisionRayPlacementInstanceDelta =
                                            static_cast<std::int64_t>(queried) -
                                            static_cast<std::int64_t>(baseline);
                                        job.collisionRayPlacementBaselineAcceptedInstances =
                                            baseline;
                                    }
                                }
                            }
                        }
                    }
                    jobs.push_back(std::move(job));
                }
            }
        }
        if ((position + 1) % 4096 == 0 || position + 1 == winners.value.size()) {
            const auto elapsed = SecondsSince(planningStarted);
            Emit(
                "\"event\":\"progress\",\"stage\":\"plan\","
                "\"completed\":" + std::to_string(position + 1) +
                ",\"total\":" + std::to_string(winners.value.size()) +
                ",\"cells_discovered\":" + std::to_string(jobs.size()) +
                ",\"eta_seconds\":" +
                (compileBaseLand ? std::string("null") :
                    std::to_string(EstimateRemaining(
                        elapsed, position + 1, winners.value.size()))));
        }
    }

    {
        auto& detail = phases.details["plan-cells"];
        detail.items = landscapeCount;
        if (slowestLandSeconds >= 0.0) {
            const auto& winner = winners.value[slowestLand];
            const auto& input = inputs[winner.pluginIndex];
            char formId[16];
            std::snprintf(formId, sizeof formId, "%08X",
                input.snapshot.Index().records[winner.recordIndex].formId);
            detail.slowest = "LAND " + std::string(formId) + " in " +
                input.path.filename().string();
            detail.slowestSeconds = slowestLandSeconds;
        }
        detail.parts.emplace_back("landscape records", SecondsSince(planningStarted));
    }
    const auto cellIndexStarted = std::chrono::steady_clock::now();
    const auto soulCairnInitializationSnapshot =
        std::move(soulCairnInitializationContexts);

    // NGIO's PrecacheGrass schedule (--ngio-task-grid). Simulated before
    // placement: the neighbour LAND rule needs each cell's load centre.
    std::map<Key, std::set<std::array<std::int32_t, 2>>> existingCells;
    std::map<std::tuple<Key, std::int32_t, std::int32_t>, const CellDefinition*>
        childCellAt;
    for (const auto& winner : winners.value) {
        if (!ngioTaskGrid) {
            break;
        }
        const auto& input = inputs[winner.pluginIndex];
        const auto& record =
            input.snapshot.Index().records[winner.recordIndex];
        if (winner.deleted || record.type != kCell ||
            (record.flags & kRecordPersistentFlag) != 0 ||
            record.worldspaceFormId == 0) {
            continue;
        }
        const auto definition = cellDefinitions.find(MakeKey(winner.key));
        if (definition == cellDefinitions.end() ||
            !definition->second.record.coordinates) {
            continue;
        }
        const auto worldspace = resolver.value.ResolveReference(
            winner.pluginIndex,
            record.worldspaceFormId,
            ogc::OutOfRangeMasterPolicy::resolveToSource);
        if (!worldspace || !worldspace.value) {
            continue;
        }
        existingCells[MakeKey(*worldspace.value)].insert(
            *definition->second.record.coordinates);
        childCellAt.emplace(
            std::make_tuple(
                MakeKey(*worldspace.value),
                (*definition->second.record.coordinates)[0],
                (*definition->second.record.coordinates)[1]),
            &definition->second);
    }

    // Fixed Dimensions worlds (DATA 0x40) always load the square
    // around WCTR. Confirmed on all 13 five-master 0x40 worlds with
    // grass, KatariahWorld and FallowstoneCaveWorldEnd included.
    phases.Part("plan-cells", "cell index", SecondsSince(cellIndexStarted));
    phases.Mark("ngio-schedule");
    const auto fixedCenterOf = [](const WorldspaceDefinition& definition) {
        std::optional<std::array<std::int32_t, 2>> fixedCenterCell;
        if (definition.record.flags &&
            (*definition.record.flags & ogc::kWorldspaceFixedDimensions) != 0 &&
            definition.record.fixedCenterCell) {
            fixedCenterCell = std::array<std::int32_t, 2>{
                (*definition.record.fixedCenterCell)[0],
                (*definition.record.fixedCenterCell)[1],
            };
        }
        return fixedCenterCell;
    };
    // Each world's schedule is independent; simulate them in parallel.
    std::vector<const std::pair<const Key, WorldspaceDefinition>*>
        worldOrder;
    for (const auto& entry : worldspaceDefinitions) {
        worldOrder.push_back(&entry);
    }
    const std::set<std::array<std::int32_t, 2>> noCells;
    std::vector<ogc::NgioWorldTaskSchedule> schedules(worldOrder.size());
    std::vector<float> scheduleSeconds(worldOrder.size(), -1.0F);
    ParallelFor(ngioTaskGrid ? worldOrder.size() : 0u, threads, [&](std::size_t index) {
        const ItemTimer timer{ scheduleSeconds[index] };
        const auto cells = existingCells.find(worldOrder[index]->first);
        schedules[index] = ogc::SimulateNgioWorldTaskSchedule(
            cells == existingCells.end() ? noCells : cells->second,
            ngioGridsToLoad,
            fixedCenterOf(worldOrder[index]->second));
    });
    phases.Items("ngio-schedule", scheduleSeconds, [&](std::size_t index) {
        return worldOrder[index]->second.record.editorId;
    });
    if (ngioTaskGrid) {
        std::map<Key, std::size_t> worldIndexOf;
        for (std::size_t index = 0; index < worldOrder.size(); ++index) {
            worldIndexOf.emplace(worldOrder[index]->first, index);
        }
        for (auto& job : jobs) {
            const auto world = worldIndexOf.find(MakeKey(job.worldspace));
            if (world == worldIndexOf.end()) {
                continue;
            }
            const auto& centers = schedules[world->second].firstLoadCenter;
            const auto center = centers.find(job.coordinates);
            if (center != centers.end()) {
                job.ngioLoadCenter = center->second;
            }
        }
    }

    if (cli.objectAware) {
        if (!ngioTaskGrid) {
            EmitError("--mode object-aware needs the NGIO task grid");
            return EXIT_FAILURE;
        }
        phases.Mark("object-scene-wait");
        objectScene = objectSceneBuild.get();
        phases.Mark("object-settings");
        if (!objectScene.world) {
            EmitError("object-aware scene: " + objectScene.error);
            return EXIT_FAILURE;
        }
        // Research (OGC_IMPROVED_AUDIT=FILE): classify every check for the
        // Improved mode's measurement; output is unchanged.
        if (std::getenv("OGC_IMPROVED_AUDIT") != nullptr) {
            objectCapsule.audit = true;
            objectCapsule.auditBoxes = objectScene.auditBoxes.get();
            objectCapsule.auditBoxKind = &objectScene.auditBoxKind;
        }
        for (const auto* entry : worldOrder) {
            std::string plugin = entry->first.first;
            for (auto& c : plugin) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            const auto found = objectScene.worldspaces.find({ plugin, entry->first.second });
            if (found != objectScene.worldspaces.end()) {
                objectWorldOf[entry->second.record.editorId] = found->second;
            }
        }
        if (const char* path = std::getenv("OGC_NGIO_LAUNCH_CENTRES")) {
            std::ifstream in(path);
            std::string world;
            std::int32_t x{}, y{};
            int launch{};
            while (in >> std::ws && std::getline(in, world, '\t') && in >> x >> y >> launch) {
                objectLaunchOfCentre.emplace(std::make_tuple(world, x, y), launch);
                const auto [slot, inserted] = objectLaunchOfWorld.emplace(world, launch);
                if (!inserted && slot->second != launch) {
                    slot->second = 0;
                }
            }
        }
        if (const char* text = std::getenv("OGC_NGIO_LAUNCH_RADII")) {
            std::stringstream stream(text);
            std::string item;
            while (std::getline(stream, item, ',')) {
                objectLaunchRadii.push_back(std::strtof(item.c_str(), nullptr));
            }
        }
        // NGIO's [RayCastConfig] values (RaycastHelper.cpp at 0173e22).
        objectCapsule.improved = cli.improved;
        if (cli.improvedFootprint) {
            objectCapsule.improvedFootprint = static_cast<float>(*cli.improvedFootprint);
        }
        objectCapsule.improvedTrunks = !cli.improvedNoTrunks;
        if (cli.ngioRayHeight) objectCapsule.height = static_cast<float>(*cli.ngioRayHeight);
        if (cli.ngioRayDepth) objectCapsule.depth = static_cast<float>(*cli.ngioRayDepth);
        if (cli.ngioRayWidth) objectCapsule.fixedWidth = *cli.ngioRayWidth;
        if (cli.ngioRayWidthMultiplier) objectCapsule.widthMultiplier = *cli.ngioRayWidthMultiplier;
        if (cli.ngioCollisionLayers) {
            const auto layers = ogc::ParseNgioCollisionLayers(*cli.ngioCollisionLayers);
            if (!layers.error.empty()) {
                EmitError("--ngio-collision-layers: " + layers.error);
                return EXIT_FAILURE;
            }
            objectCapsule.layerMask = layers.mask;
        }
        // A form exists when its own plugin defines it (LookupForm).
        const auto formExists = [&](const ogc::FormKey& key) {
            for (std::size_t p = 0; p < inputs.size(); ++p) {
                if (ogc::NormalizePluginName(inputs[p].snapshot.Header().name) != key.plugin) {
                    continue;
                }
                for (const auto& record : inputs[p].snapshot.Index().records) {
                    if ((record.formId & 0xFFFFFFu) != (key.localId & 0xFFFFFFu)) continue;
                    const auto resolved = resolver.value.ResolveRecord(p, record.formId);
                    if (resolved.error.empty() && resolved.value.plugin == key.plugin &&
                        resolved.value.localId == key.localId) {
                        return true;
                    }
                }
            }
            return false;
        };
        std::string listWarnings;
        const auto noteWarnings = [&](std::string_view setting, const ogc::NgioFormList& list) {
            for (const auto& warning : list.warnings) {
                if (!listWarnings.empty()) listWarnings += ',';
                listWarnings += JsonString(std::string(setting) + " " + warning);
            }
        };
        std::size_t ignoredForms = 0;
        std::size_t ignoredInstanceCount = 0;
        if (cli.ngioIgnoreForms) {
            const auto list = ogc::ParseNgioFormList(*cli.ngioIgnoreForms, resolver.value, formExists);
            noteWarnings("Ray-cast-ignore-forms", list);
            ignoredForms = list.runtimeIds.size();
            if (!list.runtimeIds.empty()) {
                const auto& world = *objectScene.world;
                objectIgnoredInstances.assign(world.InstanceCount(), 0);
                for (std::uint32_t i = 0; i < world.InstanceCount(); ++i) {
                    const auto& instance = world.Instance(i);
                    const auto runtime = resolver.value.EncodeRuntimeFormId(
                        ogc::FormKey{ instance.basePlugin, instance.baseLocalId });
                    if (runtime.error.empty() && list.runtimeIds.contains(runtime.value)) {
                        objectIgnoredInstances[i] = 1;
                        ++ignoredInstanceCount;
                    }
                }
                objectCapsule.ignoredInstances = &objectIgnoredInstances;
            }
        }
        if (cli.ngioIgnoreGrassForms) {
            objectIgnoredGrass = ogc::ParseNgioFormList(
                *cli.ngioIgnoreGrassForms, resolver.value, formExists);
            noteWarnings("Ray-cast-ignore-grass-forms", objectIgnoredGrass);
            if (!objectIgnoredGrass.runtimeIds.empty()) {
                objectCapsule.ignoredGrass = &objectIgnoredGrass.runtimeIds;
            }
        }
        std::size_t cliffForms = 0;
        std::size_t cliffInstanceCount = 0;
        if (cli.ngioGrassCliffs) {
            const auto list = ogc::ParseNgioFormList(
                cli.ngioGrassCliffForms ? *cli.ngioGrassCliffForms :
                    std::string(ogc::kNgioDefaultCliffForms),
                resolver.value, formExists);
            noteWarnings("Grass-cliffs-forms", list);
            cliffForms = list.runtimeIds.size();
            const auto& world = *objectScene.world;
            objectCliffInstances.assign(world.InstanceCount(), 0);
            for (std::uint32_t i = 0; i < world.InstanceCount(); ++i) {
                const auto& instance = world.Instance(i);
                const auto runtime = resolver.value.EncodeRuntimeFormId(
                    ogc::FormKey{ instance.basePlugin, instance.baseLocalId });
                if (runtime.error.empty() && list.runtimeIds.contains(runtime.value)) {
                    objectCliffInstances[i] = 1;
                    ++cliffInstanceCount;
                }
            }
            objectCapsule.cliffs = true;
            objectCapsule.cliffInstances = &objectCliffInstances;
            if (const char* order = std::getenv("OGC_NGIO_CLIFF_ORDER")) {
                using Order = ogc::NgioCapsuleSettings::CliffOrder;
                const std::string_view text(order);
                objectCapsule.cliffOrder = text == "cliff" ? Order::cliffFirst :
                    text == "object" ? Order::objectFirst :
                    text == "lowest" ? Order::lowestInstance : Order::phantom;
            }
        }
        if (objectCapsule.fixedWidth > 0.0) {
            objectCapsule.radius = ogc::NgioCheckRadius(objectCapsule, std::nullopt);
        }
        Emit(
            "\"event\":\"object-settings\",\"height\":" + JsonNumber(objectCapsule.height) +
            ",\"depth\":" + JsonNumber(objectCapsule.depth) +
            ",\"layer_mask\":" + std::to_string(objectCapsule.layerMask) +
            ",\"width\":" + JsonNumber(static_cast<float>(objectCapsule.fixedWidth)) +
            ",\"width_multiplier\":" + JsonNumber(static_cast<float>(objectCapsule.widthMultiplier)) +
            ",\"ignored_forms\":" + std::to_string(ignoredForms) +
            ",\"ignored_instances\":" + std::to_string(ignoredInstanceCount) +
            ",\"ignored_grass_forms\":" + std::to_string(objectIgnoredGrass.runtimeIds.size()) +
            ",\"grass_cliffs\":" + std::string(cli.ngioGrassCliffs ? "true" : "false") +
            ",\"improved\":" + std::string(cli.improved ? "true" : "false") +
            ",\"improved_footprint\":" + JsonNumber(objectCapsule.improvedFootprint) +
            ",\"improved_trunks\":" + std::string(objectCapsule.improvedTrunks ? "true" : "false") +
            ",\"improved_visual\":" + std::string(cli.improved && !cli.improvedNoVisual ? "true" : "false") +
            ",\"cliff_forms\":" + std::to_string(cliffForms) +
            ",\"cliff_instances\":" + std::to_string(cliffInstanceCount) +
            ",\"warnings\":[" + listWarnings + "]");
        if (cli.ngioCapsuleRadius) {
            objectCapsule.radius = *cli.ngioCapsuleRadius;
        }
        // NGIO's world order: the TESDataHandler WRLD form array (each world
        // where its defining plugin adds it), run from the back.
        for (std::size_t p = 0; p < inputs.size(); ++p) {
            const auto name = ogc::NormalizePluginName(inputs[p].snapshot.Header().name);
            for (const auto& record : inputs[p].snapshot.Index().records) {
                if (record.type != kWorldspace) {
                    continue;
                }
                const auto key = resolver.value.ResolveRecord(p, record.formId);
                if (key && key.value.plugin == name) {
                    objectWorldVisitOrder.push_back(MakeKey(key.value));
                }
            }
        }
        std::reverse(objectWorldVisitOrder.begin(), objectWorldVisitOrder.end());
        for (std::size_t index = 0; index < worldOrder.size(); ++index) {
            objectScheduleOf.emplace(worldOrder[index]->first, index);
        }
        const auto& counters = objectScene.counters;
        std::string unsupported;
        for (const auto& [type, count] : objectScene.unsupported) {
            if (!unsupported.empty()) {
                unsupported += ',';
            }
            unsupported += JsonString(type) + ':' + std::to_string(count);
        }
        // Visual meshes (--improved): shapes read, by verdict.
        std::string visualShapes;
        for (const auto& [verdict, count] : objectScene.visualShapes) {
            if (!visualShapes.empty()) {
                visualShapes += ',';
            }
            visualShapes += JsonString(verdict) + ':' + std::to_string(count);
        }
        Emit(
            "\"event\":\"object-scene\",\"references\":" +
            std::to_string(counters.references) +
            ",\"disabled\":" + std::to_string(counters.disabledReferences) +
            ",\"without_model\":" + std::to_string(counters.referencesWithoutModel) +
            ",\"missing_asset\":" + std::to_string(counters.referencesMissingAsset) +
            ",\"undecoded_model\":" + std::to_string(counters.referencesUndecodedModel) +
            ",\"without_collision\":" + std::to_string(counters.referencesWithoutCollision) +
            ",\"instances\":" + std::to_string(counters.instances) +
            ",\"models\":" + std::to_string(counters.models) +
            ",\"pieces\":" + std::to_string(counters.pieces) +
            ",\"capsule_radius\":" + (cli.ngioCapsuleRadius ?
                std::to_string(objectCapsule.radius) : std::string("null")) +
            ",\"unsupported\":{" + unsupported + "}" +
            ",\"visual_models\":" + std::to_string(counters.visualModels) +
            ",\"visual_triangles\":" + std::to_string(counters.visualTriangles) +
            ",\"visual_instances\":" + std::to_string(counters.visualInstances) +
            ",\"visual_shapes\":{" + visualShapes + "}");
    }

    if (cli.ngioCheckEvalPath) {
        // Research: predict each labelled NGIO check with the Match NGIO
        // scene. Labels: WORLD CELL CX CY X Y Z GRASS BMIN0 BMAX0 BMIN1 BMAX1
        // A|R|U (captures/private/stage2/label-checks.py).
        std::vector<const ogc::ScannedPluginSnapshot*> snapshots;
        for (const auto& input : inputs) {
            snapshots.push_back(&input.snapshot);
        }
        ogc::NgioWorldBuildOptions buildOptions;
        buildOptions.threads = threads;
        buildOptions.transposeReferenceRotation =
            std::getenv("OGC_NGIO_REF_TRANSPOSE") != nullptr;
        buildOptions.transposeNodeRotation =
            std::getenv("OGC_NGIO_NODE_TRANSPOSE") != nullptr;
        const auto buildStart = std::chrono::steady_clock::now();
        auto built = ogc::BuildNgioCollisionWorld(
            snapshots, assetSources.sources, buildOptions);
        if (!built.world) {
            EmitError("ngio collision world: " + built.error);
            return EXIT_FAILURE;
        }
        const auto& counters = built.counters;
        std::fprintf(stderr,
            "world: cells %zu refs %zu disabled %zu no-model %zu missing-asset %zu "
            "undecoded %zu no-collision %zu instances %zu | models %zu missing %zu "
            "undecoded %zu empty %zu pieces %zu large-refs %zu | %.1fs\n",
            counters.cells, counters.references, counters.disabledReferences,
            counters.referencesWithoutModel, counters.referencesMissingAsset,
            counters.referencesUndecodedModel, counters.referencesWithoutCollision,
            counters.instances, counters.models, counters.modelsMissing,
            counters.modelsUndecoded, counters.modelsWithoutCollision, counters.pieces,
            counters.largeReferences,
            std::chrono::duration<double>(std::chrono::steady_clock::now() - buildStart).count());
        for (const auto& [type, count] : built.unsupported) {
            std::fprintf(stderr, "unsupported %8zu %s\n", count, type.c_str());
        }
        for (const auto& [error, count] : built.modelErrors) {
            std::fprintf(stderr, "model-error %6zu %s\n", count, error.c_str());
        }

        if (const char* path = std::getenv("OGC_NGIO_BASE_MODELS_OUT")) {
            std::ofstream out(path);
            for (const auto& [base, info] : built.baseModels) {
                char id[16];
                std::snprintf(id, sizeof(id), "%06X", base.second);
                out << base.first << ':' << id << '\t' << info.model << '\t'
                    << info.state << '\t' << info.pieces << '\t' << info.unsupported << '\n';
            }
        }
        // Worldspace editor id -> query id and schedule.
        std::map<std::string, std::uint32_t> worldIdByEditor;
        std::map<std::string, std::size_t> scheduleByEditor;
        // UseLandData children: does the child world have its own CELL?
        std::map<std::string, Key> parentLandWorld;
        // NoGrass worlds publish no leaves (engine-reference-sweep), so their
        // checks never reach output and are not scored.
        std::set<std::string> noGrassWorld;
        for (std::size_t index = 0; index < worldOrder.size(); ++index) {
            const auto& key = worldOrder[index]->first;
            const auto& editor = worldOrder[index]->second.record.editorId;
            std::string plugin = key.first;
            for (auto& c : plugin) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            const auto found = built.worldspaces.find({ plugin, key.second });
            if (found != built.worldspaces.end()) {
                worldIdByEditor[editor] = found->second;
            }
            scheduleByEditor[editor] = index;
            const auto& record = worldOrder[index]->second.record;
            if (record.flags && (*record.flags & ogc::kWorldspaceNoGrass) != 0) {
                noGrassWorld.insert(editor);
            }
            if (std::getenv("OGC_NGIO_DUMP_WORLDS")) {
                std::fprintf(stderr, "wrld %-28s %s:%06X flags %d parent %s use %d\n",
                    editor.c_str(), key.first.c_str(), key.second,
                    record.flags ? static_cast<int>(*record.flags) : -1,
                    record.parent ? "yes" : "no",
                    record.parent ? static_cast<int>(record.parent->flags) : -1);
            }
            if (record.parent &&
                (record.parent->flags & ogc::kWorldspaceParentUseLandData) != 0) {
                parentLandWorld[editor] = key;
            }
        }
        const auto cellKind = [&](const std::string& world,
                                  std::int32_t x,
                                  std::int32_t y) -> char {
            const auto found = parentLandWorld.find(world);
            if (found == parentLandWorld.end()) {
                return '-';
            }
            return childCellAt.contains(std::make_tuple(found->second, x, y)) ? 'C' : 'T';
        };

        struct Check
        {
            std::string world;
            std::int32_t cx{};
            std::int32_t cy{};
            float x{}, y{}, z{};
            float radius{};
            char label{};
            std::string line;
        };
        std::vector<Check> checks;
        {
            std::ifstream in(*cli.ngioCheckEvalPath);
            std::string line;
            float oldRadius = 0.0F;
            float current = 0.0F;
            const float multiplier = 0.3F;
            while (std::getline(in, line)) {
                std::vector<std::string> f;
                std::size_t start = 0;
                while (true) {
                    const auto tab = line.find('\t', start);
                    f.push_back(line.substr(start, tab - start));
                    if (tab == std::string::npos) break;
                    start = tab + 1;
                }
                if (f.size() < 13) continue;
                Check check;
                check.world = f[0];
                check.cx = std::stoi(f[2]);
                check.cy = std::stoi(f[3]);
                check.x = std::stof(f[4]);
                check.y = std::stof(f[5]);
                check.z = std::stof(f[6]);
                const int b0 = std::stoi(f[8]);
                const int b1 = std::stoi(f[9]);
                const int b2 = std::stoi(f[10]);
                const int b3 = std::stoi(f[11]);
                // RaycastHelper.cpp hkpPhantomCast at 0173e22.
                float radius = 20.0F;
                if (b1 != 0 && b0 != 0) {
                    const float wx = std::abs(static_cast<float>(b1 - b0) * 0.5F);
                    const float wy = std::abs(static_cast<float>(b3 - b2) * 0.5F);
                    radius = std::max(wx, wy) * 0.5F;
                }
                radius *= multiplier;
                if (std::abs(oldRadius - radius) > 1.0F) {
                    current = radius;
                    oldRadius = radius;
                }
                check.radius = current;
                if (const char* fixed = std::getenv("OGC_NGIO_FIXED_RADIUS")) {
                    check.radius = std::strtof(fixed, nullptr);
                } else if (std::getenv("OGC_NGIO_NO_HYSTERESIS")) {
                    check.radius = radius;
                }
                check.label = f[12].empty() ? '?' : f[12][0];
                check.line = std::move(line);
                checks.push_back(std::move(check));
            }
        }
        const float depth = std::getenv("OGC_NGIO_DEPTH") ?
            std::strtof(std::getenv("OGC_NGIO_DEPTH"), nullptr) : 5.0F;
        const float height = std::getenv("OGC_NGIO_HEIGHT") ?
            std::strtof(std::getenv("OGC_NGIO_HEIGHT"), nullptr) : 150.0F;
        const float inflate = std::getenv("OGC_NGIO_INFLATE") ?
            std::strtof(std::getenv("OGC_NGIO_INFLATE"), nullptr) : 0.0F;
        std::uint64_t layerMask = (1ull << 1) | (1ull << 2) | (1ull << 13) |
            (1ull << 20) | (1ull << 31);
        if (const char* text = std::getenv("OGC_NGIO_LAYERS")) {
            layerMask = std::strtoull(text, nullptr, 0);
        }
        // Measured: limiting bodies to the visit's uGridsToLoad square loses
        // hits (objects one ring further out are in the Havok world), so no
        // filter unless OGC_NGIO_WINDOW_HALF asks for one.
        const bool windowFilter = std::getenv("OGC_NGIO_WINDOW_HALF") != nullptr;
        // Research: OGC_NGIO_PRESENCE=large keeps objects outside the visit's
        // square only when persistent or a large reference within
        // OGC_NGIO_LARGE_HALF (default 5, uLargeRefLODGridSize 11) cells.
        const bool presenceLarge = std::getenv("OGC_NGIO_PRESENCE") != nullptr &&
            std::string_view(std::getenv("OGC_NGIO_PRESENCE")) == "large";
        const int largeHalf = std::getenv("OGC_NGIO_LARGE_HALF") ?
            std::atoi(std::getenv("OGC_NGIO_LARGE_HALF")) : 5;
        // NGIO 0173e22 resizes its capsule by writing hkpCapsuleShape+0x28,
        // but m_radius is at +0x20 (constructor 0x140B1EED0), so a process
        // keeps its first check's radius. Research: per-launch radii, with
        // each cell's launch taken from its first load centre.
        std::map<std::tuple<std::string, std::int32_t, std::int32_t>, int> launchOfCentre;
        std::map<std::string, int> launchOfWorld;  // 0 when split over launches
        std::vector<float> launchRadii;
        if (const char* path = std::getenv("OGC_NGIO_LAUNCH_CENTRES")) {
            std::ifstream in(path);
            std::string world;
            std::int32_t x{}, y{};
            int launch{};
            while (in >> std::ws && std::getline(in, world, '\t') && in >> x >> y >> launch) {
                launchOfCentre.emplace(std::make_tuple(world, x, y), launch);
                const auto [slot, inserted] = launchOfWorld.emplace(world, launch);
                if (!inserted && slot->second != launch) {
                    slot->second = 0;
                }
            }
        }
        if (const char* text = std::getenv("OGC_NGIO_LAUNCH_RADII")) {
            std::stringstream stream(text);
            std::string item;
            while (std::getline(stream, item, ',')) {
                launchRadii.push_back(std::strtof(item.c_str(), nullptr));
            }
        }
        std::vector<int> launchOf(checks.size(), 0);
        std::vector<std::optional<std::array<std::int32_t, 2>>> centreOf(checks.size());
        const auto half = std::getenv("OGC_NGIO_WINDOW_HALF") ?
            std::atoi(std::getenv("OGC_NGIO_WINDOW_HALF")) : ngioGridsToLoad / 2;
        std::vector<std::int32_t> hitInstance(checks.size(), -1);
        std::vector<std::uint8_t> evaluated(checks.size());
        const bool clearanceWanted = std::getenv("OGC_NGIO_CLEARANCE") != nullptr;
        std::vector<float> clearance(checks.size(), 64.0F);
        std::vector<std::string> nearest(checks.size(), "-");
        const auto queryStart = std::chrono::steady_clock::now();
        ParallelFor(checks.size(), threads, [&](std::size_t i) {
            const auto& check = checks[i];
            const auto world = worldIdByEditor.find(check.world);
            if (world == worldIdByEditor.end() || noGrassWorld.contains(check.world)) {
                return;
            }
            std::optional<std::array<std::int32_t, 2>> centre;
            const auto schedule = scheduleByEditor.find(check.world);
            if (schedule != scheduleByEditor.end() && !schedules.empty()) {
                const auto& first = schedules[schedule->second].firstLoadCenter;
                const auto found = first.find({ check.cx, check.cy });
                if (found != first.end()) {
                    centre = found->second;
                }
            }
            float radius = check.radius;
            centreOf[i] = centre;
            if (centre) {
                const auto launch = launchOfCentre.find(
                    std::make_tuple(check.world, (*centre)[0], (*centre)[1]));
                if (launch != launchOfCentre.end()) {
                    launchOf[i] = launch->second;
                }
            }
            if (launchOf[i] == 0) {
                const auto launch = launchOfWorld.find(check.world);
                if (launch != launchOfWorld.end()) {
                    launchOf[i] = launch->second;
                }
            }
            if (!launchRadii.empty()) {
                if (launchOf[i] < 1 ||
                    static_cast<std::size_t>(launchOf[i]) > launchRadii.size()) {
                    return;
                }
                radius = launchRadii[static_cast<std::size_t>(launchOf[i] - 1)];
            }
            evaluated[i] = 1;
            const auto hit = built.world->QueryCapsule(
                world->second,
                { check.x, check.y, check.z - depth },
                { check.x, check.y, check.z + height },
                radius + inflate,
                layerMask,
                [&](const std::array<std::int32_t, 2>& cell) {
                    return !windowFilter || !centre ||
                        (std::abs(cell[0] - (*centre)[0]) <= half &&
                         std::abs(cell[1] - (*centre)[1]) <= half);
                },
                [&](const ogc::NgioInstance& instance) {
                    if (!presenceLarge || !centre || instance.persistent) return true;
                    const auto ring = std::max(std::abs(instance.cell[0] - (*centre)[0]),
                        std::abs(instance.cell[1] - (*centre)[1]));
                    return ring <= half || (instance.large && ring <= largeHalf);
                });
            if (hit) {
                hitInstance[i] = static_cast<std::int32_t>(hit->instance);
            }
            if (clearanceWanted) {
                std::uint32_t nearInstance = 0;
                std::uint32_t nearPiece = 0;
                clearance[i] = built.world->MinimumClearance(
                    world->second,
                    { check.x, check.y, check.z - depth },
                    { check.x, check.y, check.z + height },
                    radius, layerMask, 64.0F, &nearInstance, &nearPiece);
                if (clearance[i] < 64.0F) {
                    const auto& instance = built.world->Instance(nearInstance);
                    const auto& piece = built.world->Model(instance.model).pieces[nearPiece];
                    const auto& r = instance.toWorld.rotation;
                    const bool upright = std::abs(r[2][2]) > 0.9999F;
                    const bool identity = upright && std::abs(r[0][0] - 1.0F) < 1e-6F;
                    char text[160];
                    std::snprintf(text, sizeof(text), "%s:%06X/%u/%u/%.4f/%.4f/%c",
                        instance.basePlugin.c_str(), instance.baseLocalId,
                        piece.pointCount, piece.layer, piece.radius,
                        instance.toWorld.scale,
                        identity ? 'I' : upright ? 'Z' : 'X');
                    nearest[i] = text;
                }
            }
        });
        std::map<std::string, std::size_t> confusion;
        std::map<std::string, std::size_t> falseHitsByBase;
        for (std::size_t i = 0; i < checks.size(); ++i) {
            if (!evaluated[i]) {
                ++confusion["unevaluated"];
                continue;
            }
            const bool predicted = hitInstance[i] >= 0;
            const char label = checks[i].label;
            ++confusion[std::string(1, label) + (predicted ? "/hit" : "/clear")];
            if (predicted && label == 'A') {
                const auto& instance = built.world->Instance(
                    static_cast<std::uint32_t>(hitInstance[i]));
                char buffer[96];
                std::snprintf(buffer, sizeof(buffer), "%s:%06X",
                    instance.basePlugin.c_str(), instance.baseLocalId);
                ++falseHitsByBase[buffer];
            }
        }
        std::fprintf(stderr, "queries %.1fs\n",
            std::chrono::duration<double>(std::chrono::steady_clock::now() - queryStart).count());
        for (const auto& [key, count] : confusion) {
            std::fprintf(stderr, "confusion %-12s %zu\n", key.c_str(), count);
        }
        std::vector<std::pair<std::size_t, std::string>> ranked;
        for (const auto& [base, count] : falseHitsByBase) {
            ranked.push_back({ count, base });
        }
        std::sort(ranked.rbegin(), ranked.rend());
        for (std::size_t i = 0; i < ranked.size() && i < 25; ++i) {
            std::fprintf(stderr, "false-hit %8zu %s\n", ranked[i].first, ranked[i].second.c_str());
        }
        if (const char* path = std::getenv("OGC_NGIO_EVAL_OUT")) {
            std::ofstream out(path);
            for (std::size_t i = 0; i < checks.size(); ++i) {
                out << checks[i].line << '\t' << checks[i].radius << '\t'
                    << clearance[i] << '\t'
                    << cellKind(checks[i].world, checks[i].cx, checks[i].cy) << '\t'
                    << nearest[i] << '\t' << launchOf[i] << '\t'
                    << (centreOf[i] ? std::to_string((*centreOf[i])[0]) + "," +
                            std::to_string((*centreOf[i])[1]) : std::string("-")) << '\t';
                if (hitInstance[i] >= 0) {
                    const auto& instance = built.world->Instance(
                        static_cast<std::uint32_t>(hitInstance[i]));
                    char buffer[192];
                    std::snprintf(buffer, sizeof(buffer), "%s:%06X@%s:%06X%s%s#%d,%d",
                        instance.basePlugin.c_str(), instance.baseLocalId,
                        instance.referencePlugin.c_str(), instance.referenceLocalId,
                        instance.hasEnableParent ? "+xesp" : "",
                        instance.persistent ? "+persistent" : instance.large ? "+large" : "",
                        instance.cell[0], instance.cell[1]);
                    out << buffer;
                } else {
                    out << (evaluated[i] ? "-" : "?");
                }
                out << '\n';
            }
        }
        return EXIT_SUCCESS;
    }

    if (deferPlacement) {
        // The same inputs the plan loop used: the decoded LAND, the planned
        // Soul Cairn initialization, the effective grass links and the water.
        std::vector<std::optional<ogc::BaseLandCompileResult>> placements(
            jobs.size());
        // Each result is compacted as soon as its cell is placed, so the
        // full per-batch form of every cell is never held at once.
        std::vector<std::shared_ptr<const ogc::CompactPlacement>> compactPlacements(
            jobs.size());
        std::vector<std::string> placementFailures(jobs.size());
        const auto deferredLandscape = [&](const auto& job, std::string& error)
            -> std::optional<ogc::LandscapeRecord> {
            const auto& input = inputs[job.winningPluginIndex];
            const auto& record =
                input.snapshot.Index().records[job.winningRecordIndex];
            const auto payload =
                ogc::ReadRecordPayload(input.snapshot.Bytes(), record);
            if (!payload) {
                error = input.path.string() + ": " + payload.error;
                return std::nullopt;
            }
            auto landscape = ogc::DecodeLandscapeRecord(payload.bytes, record);
            if (!landscape) {
                error = input.path.string() + ": " + landscape.error;
                return std::nullopt;
            }
            if (job.soulCairnInitializationIndex != kNoSoulCairnInitialization &&
                !ogc::ApplyConfirmedSoulCairnRuntimeInitialization(
                    landscape.value,
                    soulCairnInitializationSnapshot[
                        job.soulCairnInitializationIndex])) {
                error = "planned Soul Cairn initialization was rejected on replay";
                return std::nullopt;
            }
            if (job.missingHeightLandDefault &&
                !ogc::ApplyMissingHeightLandInitialization(
                    landscape.value,
                    *job.missingHeightLandDefault)) {
                error = "planned missing-height LAND initialization was rejected on replay";
                return std::nullopt;
            }
            return std::move(landscape.value);
        };
        // Object-aware without --ngio-capsule-radius: NGIO keeps its first
        // check's radius for the process. The first check is the first
        // candidate of the first cell NGIO generates that has one: worlds in
        // reverse form-array order (0173e22 src/GidFileCache.cpp:388-409,
        // 435-440), load centres in schedule order, the centre cell first
        // (Inference, 3 of 3 launches), then the visit's other new cells
        // row by row from the bottom left. A cell's first candidate does not
        // depend on the radius, so the cells are placed until one has one.
        phases.Mark("ngio-radius");
        if (objectScene.world && !cli.ngioCapsuleRadius) {
            std::map<std::tuple<Key, std::int32_t, std::int32_t>, std::size_t> jobAt;
            for (std::size_t index = 0; index < jobs.size(); ++index) {
                if (jobs[index].placementDeferred) {
                    jobAt.emplace(std::make_tuple(MakeKey(jobs[index].worldspace),
                        jobs[index].coordinates[0], jobs[index].coordinates[1]), index);
                }
            }
            const auto lower = [](std::string text) {
                for (auto& c : text) {
                    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                }
                return text;
            };
            // NGIO's visits in order; a restart begins a new process after
            // the named centre (--ngio-restart-after).
            struct Visit
            {
                Key world;
                std::size_t schedule;
                std::array<std::int32_t, 2> centre;
                std::size_t launch;
            };
            std::vector<Visit> visits;
            std::size_t launch = 0;
            for (const auto& world : objectWorldVisitOrder) {
                const auto schedule = objectScheduleOf.find(world);
                if (schedule == objectScheduleOf.end()) {
                    continue;
                }
                const auto definition = worldspaceDefinitions.find(world);
                const auto editor = definition == worldspaceDefinitions.end() ?
                    std::string() : lower(definition->second.record.editorId);
                for (const auto& centre : schedules[schedule->second].centers) {
                    visits.push_back({ world, schedule->second, centre, launch });
                    for (const auto& restart : cli.ngioRestartsAfter) {
                        if (lower(restart.worldspace) == editor &&
                            restart.x == centre[0] && restart.y == centre[1]) {
                            ++launch;
                        }
                    }
                }
            }
            objectLaunchRadius.assign(launch + 1, objectCapsule.radius);
            std::vector<std::string> decidedAt(launch + 1);
            std::vector<bool> derived(launch + 1, false);
            for (const auto& visit : visits) {
                objectVisitLaunch.emplace(
                    std::make_tuple(visit.world, visit.centre[0], visit.centre[1]), visit.launch);
                objectWorldFirstLaunch.emplace(visit.world, visit.launch);
                if (derived[visit.launch]) {
                    continue;
                }
                const auto& plan = schedules[visit.schedule];
                const auto& centre = visit.centre;
                // A process's first check is in the first cell NGIO loads:
                // the grid row by row from the bottom left (runs C and C2).
                std::vector<std::array<std::int32_t, 2>> cells;
                for (std::int32_t dy = -ngioGridsToLoad / 2; dy <= ngioGridsToLoad / 2; ++dy) {
                    for (std::int32_t dx = -ngioGridsToLoad / 2; dx <= ngioGridsToLoad / 2; ++dx) {
                        {
                            cells.push_back({ centre[0] + dx, centre[1] + dy });
                        }
                    }
                }
                for (const auto& cell : cells) {
                    const auto first = plan.firstLoadCenter.find(cell);
                    if (first == plan.firstLoadCenter.end() || first->second != centre) {
                        continue;
                    }
                    const auto found = jobAt.find(std::make_tuple(visit.world, cell[0], cell[1]));
                    if (found == jobAt.end()) {
                        continue;
                    }
                    const auto& job = jobs[found->second];
                    std::string error;
                    const auto landscape = deferredLandscape(job, error);
                    if (!landscape) {
                        continue;
                    }
                    std::optional<float> radius;
                    (void)placeEngineCell(job, *landscape, &radius);
                    if (radius) {
                        objectLaunchRadius[visit.launch] = *radius;
                        derived[visit.launch] = true;
                        decidedAt[visit.launch] = job.worldspaceEditorId + "(" +
                            std::to_string(cell[0]) + "," + std::to_string(cell[1]) + ")";
                        break;
                    }
                }
            }
            objectChecks = 0;
            objectRejections = 0;
            for (std::size_t l = 0; l < objectLaunchRadius.size(); ++l) {
                Emit("\"event\":\"object-capsule-radius\",\"launch\":" +
                    std::to_string(l + 1) + ",\"radius\":" +
                    std::to_string(objectLaunchRadius[l]) + ",\"source\":" +
                    JsonString(derived[l] ? "first-check" : "default") +
                    ",\"cell\":" + JsonString(decidedAt[l]));
            }
            objectCapsule.radius = objectLaunchRadius.front();
        }
        // Each worker writes only its own job; failures are reported in job
        // order below.
        std::vector<char> summaryOverflowed(jobs.size());
        phases.Mark("place-cells");
        std::vector<float> placeSeconds(jobs.size(), -1.0F);
        ParallelFor(jobs.size(), threads, [&](std::size_t index) {
            auto& job = jobs[index];
            if (!job.placementDeferred) {
                return;
            }
            const ItemTimer timer{ placeSeconds[index] };
            auto landscape = deferredLandscape(job, placementFailures[index]);
            if (!landscape) {
                return;
            }
            placements[index] = placeEngineCell(job, *landscape);
            if (placements[index] && !applyPlacementSummary(job, *placements[index])) {
                summaryOverflowed[index] = 1;
            }
            if (placements[index] && generateGrass && !selfCheck) {
                auto compact = ogc::CompactPlacementResult(*placements[index]);
                if (!compact) {
                    placementFailures[index] = "placement result does not fit the compact form";
                    placements[index].reset();
                    return;
                }
                compactPlacements[index] =
                    std::make_shared<const ogc::CompactPlacement>(std::move(*compact));
                placements[index].reset();
                placements[index].emplace();  // marks the cell as placed
            }
        });
        phases.Items("place-cells", placeSeconds,
            [&](std::size_t index) { return CellText(jobs[index]); });
        for (std::size_t index = 0; index < jobs.size(); ++index) {
            auto& job = jobs[index];
            if (!job.placementDeferred) {
                continue;
            }
            if (!placementFailures[index].empty() || !placements[index]) {
                EmitError(placementFailures[index].empty() ?
                    "deferred placement did not run" : placementFailures[index]);
                return EXIT_FAILURE;
            }
            if (summaryOverflowed[index] != 0) {
                EmitError("logical placement payload size overflowed");
                return EXIT_FAILURE;
            }
            if (generateGrass && !selfCheck) {
                job.placementResult = std::move(compactPlacements[index]);
            }
            placements[index].reset();
        }
    }
    phases.Mark("ngio-task-grid");
    std::ranges::sort(jobs, [](const CellJob& left, const CellJob& right) {
        return std::tie(
                   left.worldspace.plugin,
                   left.worldspace.localId,
                   left.coordinates[1],
                   left.coordinates[0]) <
            std::tie(
                   right.worldspace.plugin,
                   right.worldspace.localId,
                   right.coordinates[1],
                   right.coordinates[0]);
    });
    neighborCache.Reset();
    EmitLandSupplierConflicts(jobs, inputs, cellDefinitions);

    if (ngioTaskGrid) {
        // Publish exactly the cells NGIO's PrecacheGrass scheduler loads, and
        // build UseLandData child worlds from their parent's LAND. Both rules
        // are confirmed by experiments/engine-reference-sweep.md.
        const auto landOwner = [&](const Key& start) -> std::optional<Key> {
            auto current = start;
            for (std::size_t depth = 0;
                 depth <= worldspaceDefinitions.size();
                 ++depth) {
                const auto found = worldspaceDefinitions.find(current);
                if (found == worldspaceDefinitions.end()) {
                    return std::nullopt;
                }
                const auto& record = found->second.record;
                if (!record.parent ||
                    (record.parent->flags &
                        ogc::kWorldspaceParentUseLandData) == 0) {
                    return current;
                }
                if (!found->second.resolvedParent) {
                    return std::nullopt;
                }
                current = MakeKey(*found->second.resolvedParent);
            }
            return std::nullopt;
        };

        std::map<std::tuple<Key, std::int32_t, std::int32_t>, std::size_t>
            jobByCell;
        for (std::size_t index = 0; index < jobs.size(); ++index) {
            jobByCell.emplace(
                std::make_tuple(
                    MakeKey(jobs[index].worldspace),
                    jobs[index].coordinates[0],
                    jobs[index].coordinates[1]),
                index);
        }


        std::vector<CellJob> scheduled;
        scheduled.reserve(jobs.size());
        for (std::size_t worldIndex = 0; worldIndex < worldOrder.size(); ++worldIndex) {
            const auto& worldKey = worldOrder[worldIndex]->first;
            const auto& definition = worldOrder[worldIndex]->second;
            const auto cells = existingCells.find(worldKey);
            const auto fixedCenterCell = fixedCenterOf(definition);
            const auto& schedule = schedules[worldIndex];
            const auto generationsAt =
                [&](const std::array<std::int32_t, 2>& cell) -> std::size_t {
                const auto found = schedule.generations.find(cell);
                return found == schedule.generations.end() ? 1u : found->second;
            };
            const auto loadCenterAt = [&](const std::array<std::int32_t, 2>& cell)
                -> std::optional<std::array<std::int32_t, 2>> {
                const auto found = schedule.firstLoadCenter.find(cell);
                if (found == schedule.firstLoadCenter.end()) {
                    return std::nullopt;
                }
                return found->second;
            };
            const auto owner = landOwner(worldKey);
            std::size_t kept = 0;
            std::size_t omitted = 0;
            std::size_t parentLand = 0;
            std::size_t missingParentLand = 0;
            if (owner && *owner != worldKey) {
                for (const auto& cell : schedule.loadedCells) {
                    const auto source = jobByCell.find(
                        std::make_tuple(*owner, cell[0], cell[1]));
                    if (source == jobByCell.end()) {
                        ++missingParentLand;
                        continue;
                    }
                    auto clone = jobs[source->second];
                    clone.worldspaceEditorId = definition.record.editorId;
                    clone.rawWorldspaceFlags = definition.record.flags;
                    // The child's own CELL supplies the water level when it
                    // has one.
                    const auto childCell = childCellAt.find(
                        std::make_tuple(worldKey, cell[0], cell[1]));
                    const auto childIndex = worldspaceNodeIndexes.find(worldKey);
                    if (childCell != childCellAt.end() &&
                        childIndex != worldspaceNodeIndexes.end()) {
                        clone.cellFlags = childCell->second->record.flags;
                        clone.cellWaterLevel = childCell->second->record.waterLevel;
                        clone.waterResolution = ogc::ResolveExteriorCellWater(
                            childCell->second->record.flags,
                            childCell->second->record.waterLevel,
                            worldspaceWaterNodes,
                            childIndex->second);
                        clone.placementResult.reset();
                    } else if (childIndex != worldspaceNodeIndexes.end()) {
                        // No child CELL: the engine builds a temporary cell
                        // that has no XCLW of its own. Its water is the child
                        // world's default, following UseWaterData, and not
                        // the parent CELL's level. Confirmed on 17 corpus
                        // leaves in RiftenWorld, SolitudeWorld,
                        // WhiterunDragonsreachWorld and WindhelmPitWorldspace.
                        clone.waterResolution = ogc::ResolveWorldspaceDefaultWater(
                            worldspaceWaterNodes,
                            childIndex->second);
                        clone.placementResult.reset();
                    }
                    clone.ngioGenerations = generationsAt(cell);
                    clone.ngioLoadCenter = loadCenterAt(cell);
                    scheduled.push_back(std::move(clone));
                    ++parentLand;
                }
                for (const auto& job : jobs) {
                    omitted += MakeKey(job.worldspace) == worldKey;
                }
            } else {
                for (const auto& job : jobs) {
                    if (MakeKey(job.worldspace) != worldKey) {
                        continue;
                    }
                    if (schedule.loadedCells.contains(job.coordinates)) {
                        scheduled.push_back(job);
                        scheduled.back().ngioGenerations =
                            generationsAt(job.coordinates);
                        scheduled.back().ngioLoadCenter =
                            loadCenterAt(job.coordinates);
                        ++kept;
                    } else {
                        ++omitted;
                    }
                }
            }
            Emit(
                "\"event\":\"ngio-task-grid\",\"worldspace\":" +
                JsonString(FormKeyText(ogc::FormKey{
                    worldKey.first, worldKey.second })) +
                ",\"editor_id\":" + JsonString(definition.record.editorId) +
                ",\"existing_cells\":" +
                std::to_string(cells == existingCells.end() ?
                    0u : cells->second.size()) +
                ",\"centers\":" + std::to_string(schedule.centers.size()) +
                ",\"center_list\":[" + [&] {
                    std::string list;
                    for (const auto& center : schedule.centers) {
                        if (!list.empty()) {
                            list += ",";
                        }
                        list += "[" + std::to_string(center[0]) + "," +
                            std::to_string(center[1]) + "]";
                    }
                    return list;
                }() + "]" +
                ",\"fixed_center_cell\":" + (fixedCenterCell ?
                    "[" + std::to_string((*fixedCenterCell)[0]) + "," +
                        std::to_string((*fixedCenterCell)[1]) + "]" :
                    std::string("null")) +
                ",\"loaded_cells\":" +
                std::to_string(schedule.loadedCells.size()) +
                ",\"land_owner\":" + (owner ? JsonString(FormKeyText(
                    ogc::FormKey{ owner->first, owner->second })) :
                    std::string("null")) +
                ",\"kept_jobs\":" + std::to_string(kept) +
                ",\"omitted_jobs\":" + std::to_string(omitted) +
                ",\"parent_land_jobs\":" + std::to_string(parentLand) +
                ",\"loaded_cells_without_parent_land\":" +
                std::to_string(missingParentLand));
        }
        jobs = std::move(scheduled);
        neighborCache.Reset();
    }

    phases.Mark("assemble");
    std::size_t generationFailedCells = generateGrass ?
        missingCellCoordinates + missingContextReferences : 0u;
    std::size_t generationBlockedCells = 0;
    std::uint64_t generationEstimatedBytes = 0;
    bool generationEstimateComplete = generationFailedCells == 0;
    std::size_t resumePreflightExistingFiles = 0;
    std::size_t resumePreflightIdenticalFiles = 0;
    std::size_t resumePreflightMissingFiles = 0;
    std::uint64_t resumePreflightIdenticalBytes = 0;
    std::size_t collisionCgidAssemblyReadyCells = 0;
    std::size_t collisionCgidAssemblyBlockedCells = 0;
    std::size_t collisionCgidAssemblyFailedCells = 0;
    std::uint64_t collisionCgidAssemblyTypes = 0;
    std::uint64_t collisionCgidAssemblyDuplicateTypes = 0;
    std::uint64_t collisionCgidAssemblyPatches = 0;
    std::uint64_t collisionCgidAssemblyInstances = 0;
    std::uint64_t collisionCgidAssemblyBytes = 0;
    std::size_t collisionCgidAssemblyCellsWithEmptyOutput = 0;
    bool collisionCgidAssemblyOperationalFailure = false;
    std::string collisionCgidAssemblyOperationalError;
    if (generateGrass || collisionCgidAssemblyPreflight) {
        std::set<Key> requestedKeys;
        std::vector<ogc::GrassGeometryRequest> requests;
        for (const auto& job : jobs) {
            // Collision assembly is only attempted for a ready ray result.
            // Do not resolve terrain geometry for semantic blocked/not-run
            // cells: their missing grass assets must not become an unrelated
            // operational failure before the blocked diagnostic is emitted.
            if (collisionCgidAssemblyPreflight &&
                job.collisionRayPlacementStatus != "ready") {
                continue;
            }
            for (const auto& summary : job.placementTypeSummaries) {
                const auto key = MakeKey(summary.key);
                if (!requestedKeys.insert(key).second) {
                    continue;
                }
                const auto grass = grassDefinitions.find(key);
                if (grass == grassDefinitions.end()) {
                    EmitError(
                        "encountered GRAS disappeared before geometry resolution");
                    return EXIT_FAILURE;
                }
                requests.push_back({ summary.key, grass->second.model });
            }
        }
        const auto catalog = ogc::ResolveGrassGeometryCatalog(
            requests,
            assetSources.sources);
        if (!catalog) {
            // Name the mod folder or archive that supplied the model.
            std::string from;
            if (catalog.provenance) {
                for (const auto& specification : assetSources.specifications) {
                    if (specification.sourceName == catalog.provenance->sourceName) {
                        from = "; supplied by " + specification.path.string() +
                            (catalog.provenance->location.empty() ? std::string() :
                                " (" + catalog.provenance->location + ")");
                    }
                }
            }
            EmitError(
                "grass geometry " + FormKeyText(catalog.grass) +
                " at request " + std::to_string(catalog.requestIndex) +
                ": " + catalog.error + from);
            return EXIT_FAILURE;
        }
        resolvedGeometry.reserve(catalog.entries.size());
        for (const auto& entry : catalog.entries) {
            resolvedGeometry.push_back(entry.assembly);
            const auto sourceKind = entry.provenance.kind ==
                    ogc::AssetSourceKind::looseFile ?
                "loose" :
                (entry.provenance.kind == ogc::AssetSourceKind::bsaArchive ?
                    "bsa" : "memory");
            Emit(
                "\"event\":\"grass-geometry\",\"grass\":" +
                JsonString(FormKeyText(entry.assembly.grass)) +
                ",\"model_path\":" +
                JsonString(entry.normalizedModelPath) +
                ",\"source_kind\":" + JsonString(sourceKind) +
                ",\"source_name\":" +
                JsonString(entry.provenance.sourceName) +
                ",\"source_location\":" +
                JsonString(entry.provenance.location) +
                ",\"asset_bytes\":" +
                std::to_string(entry.assetBytes) +
                ",\"asset_sha256\":" +
                JsonString(entry.assetSha256) +
                ",\"root_type\":" + JsonString(entry.rootBlockType) +
                ",\"child_type\":" + JsonString(entry.blockType) +
                ",\"child_block_index\":" +
                std::to_string(entry.childBlockIndex) +
                ",\"triangle_count\":" +
                std::to_string(entry.assembly.triangleCount) +
                ",\"vertex_count\":" +
                std::to_string(entry.assembly.vertexCount));
        }

        const auto assembleJob = [&](
                                      const CellJob& job,
                                      bool collisionAware) {
            if (!collisionAware && job.placementResult) {
                // The plan's placement for exactly these inputs.
                return ogc::AssembleNgioLogicalCgid(
                    ogc::ExpandPlacement(*job.placementResult),
                    resolvedGeometry,
                    job.coordinates,
                    ogc::CgidTriangleTotalPolicy::canonicalZero,
                    typeDuplicationPolicy);
            }
            ogc::LogicalCgidAssemblyResult failed;
            failed.status = ogc::LogicalCgidAssemblyStatus::invalidPlacement;
            if (job.winningPluginIndex >= inputs.size()) {
                failed.error = "winning LAND plugin index is invalid";
                return failed;
            }
            const auto& input = inputs[job.winningPluginIndex];
            if (job.winningRecordIndex >= input.snapshot.Index().records.size()) {
                failed.error = "winning LAND record index is invalid";
                return failed;
            }
            const auto& record =
                input.snapshot.Index().records[job.winningRecordIndex];
            const auto payload = ogc::ReadRecordPayload(input.snapshot.Bytes(), record);
            if (!payload) {
                failed.error = payload.error;
                return failed;
            }
            auto landscape = ogc::DecodeLandscapeRecord(
                payload.bytes, record);
            if (!landscape) {
                failed.error = landscape.error;
                return failed;
            }
            if (job.missingHeightLandDefault &&
                !ogc::ApplyMissingHeightLandInitialization(
                    landscape.value,
                    *job.missingHeightLandDefault)) {
                failed.error =
                    "planned missing-height LAND initialization was rejected";
                return failed;
            }
            const auto worldspaceDefinition = worldspaceDefinitions.find(
                MakeKey(job.worldspace));
            const auto cellDefinition = cellDefinitions.find(
                MakeKey(job.cell));
            const bool hasSoulCairnInitialization =
                job.soulCairnInitializationIndex !=
                kNoSoulCairnInitialization;
            if (hasSoulCairnInitialization &&
                static_cast<std::size_t>(job.soulCairnInitializationIndex) >=
                    soulCairnInitializationSnapshot.size()) {
                failed.error =
                    "assembly Soul Cairn initialization context index is invalid";
                return failed;
            }
            const bool missingAssemblyContext =
                worldspaceDefinition == worldspaceDefinitions.end() ||
                cellDefinition == cellDefinitions.end() ||
                !cellDefinition->second.record.coordinates;
            if (missingAssemblyContext) {
                if (!collisionAware && !hasSoulCairnInitialization) {
                    const auto placement = ogc::CompileBaseLandCell(
                        ogc::LandscapeSurfaceCellView{
                            job.coordinates,
                            &landscape.value,
                        },
                        job.effectiveGrassLinks,
                        baseLandGrassDefinitions,
                        job.waterResolution,
                        compileSettings);
                    return ogc::AssembleNgioLogicalCgid(
                        placement,
                        resolvedGeometry,
                        job.coordinates,
                        ogc::CgidTriangleTotalPolicy::canonicalZero,
                        typeDuplicationPolicy);
                }
                if (hasSoulCairnInitialization) {
                    failed.error =
                        "assembly snapshot lost Soul Cairn worldspace or cell definition";
                    return failed;
                }
            }
            else {
                const auto assemblyContext =
                    BuildSoulCairnInitializationContext(
                    job.landscape,
                    landscape.value,
                    job.winningPluginIndex,
                    job.winningRecordIndex,
                    input.snapshot.Header().name,
                    job.worldspace,
                    worldspaceDefinition->second,
                    job.cell,
                    cellDefinition->second,
                    job.coordinates,
                    landscape.value.layers.size());
                if (!hasSoulCairnInitialization) {
                    if (assemblyContext) {
                        failed.error =
                            "assembly found an unplanned Soul Cairn initialization context";
                        return failed;
                    }
                } else {
                    const auto& plannedContext =
                        soulCairnInitializationSnapshot[
                            job.soulCairnInitializationIndex];
                    if (!assemblyContext || *assemblyContext != plannedContext) {
                        failed.error =
                            "assembly Soul Cairn initialization context disagrees with plan snapshot";
                        return failed;
                    }
                    if (!ogc::ApplyConfirmedSoulCairnRuntimeInitialization(
                            landscape.value,
                            plannedContext)) {
                        failed.error =
                            "assembly Soul Cairn initialization context was rejected";
                        return failed;
                    }
                }
            }
            ogc::BaseLandCompileResult placement;
            if (collisionAware) {
                if (!collisionScenePreflightContext ||
                    job.collisionRayPlacementStatus != "ready") {
                    failed.error =
                        "collision CGID assembly requires a ready planned ray placement";
                    return failed;
                }
                const ogc::GrassSceneCellIdentity identity{
                    job.worldspace,
                    job.cell,
                    job.coordinates,
                };
                const auto collision =
                    ogc::BuildCollisionScenePreflightCellSnapshot(
                        *collisionScenePreflightContext,
                        identity);
                if (!collision || !collision.snapshot ||
                    !collision.summary.providerReady ||
                    collision.summary.status !=
                        ogc::CollisionScenePreflightCellStatus::ready) {
                    failed.error = collision.summary.error.empty() ?
                        "collision CGID assembly could not rebuild the ready provider" :
                        collision.summary.error;
                    return failed;
                }
                ogc::NgioCollisionSceneQuery query(
                    identity,
                    identity,
                    collision.snapshot->Provider(),
                    collisionRaySettings);
                auto querySettings = compileSettings;
                querySettings.sceneQueryPolicy =
                    ogc::GrassSceneQueryPolicy::requireQuery;
                placement = ogc::CompileBaseLandCell(
                    ogc::LandscapeSurfaceCellView{
                        job.coordinates,
                        &landscape.value,
                    },
                    job.effectiveGrassLinks,
                    baseLandGrassDefinitions,
                    job.waterResolution,
                    querySettings,
                    &query,
                    &identity);
                const auto& counters = placement.counters;
                const auto actualStatus = BaseLandCompileStatusText(
                    placement.status);
                const bool baselineBound =
                    job.collisionRayPlacementBaselineAcceptedInstances &&
                    job.collisionRayPlacementInstanceDelta &&
                    job.placementStatus == "ready";
                std::optional<std::int64_t> actualDelta;
                if (baselineBound &&
                    counters.acceptedInstances <= static_cast<std::uint64_t>(
                        (std::numeric_limits<std::int64_t>::max)())) {
                    actualDelta = static_cast<std::int64_t>(
                            counters.acceptedInstances) -
                        static_cast<std::int64_t>(
                            *job.collisionRayPlacementBaselineAcceptedInstances);
                }
                const bool countersMatch =
                    actualStatus == job.collisionRayPlacementStatus &&
                    counters.candidatesTested ==
                        job.collisionRayPlacementCandidates &&
                    counters.sceneQueries ==
                        job.collisionRayPlacementSceneQueries &&
                    counters.sceneAcceptedUnchanged ==
                        job.collisionRayPlacementAcceptedUnchanged &&
                    counters.acceptedInstances ==
                        job.collisionRayPlacementAcceptedInstances &&
                    counters.sceneRejected ==
                        job.collisionRayPlacementRejected &&
                    counters.sceneRelocated ==
                        job.collisionRayPlacementRelocated &&
                    counters.sceneUnsupported ==
                        job.collisionRayPlacementUnsupported &&
                    counters.sceneErrors ==
                        job.collisionRayPlacementErrors &&
                    baselineBound &&
                    *job.collisionRayPlacementBaselineAcceptedInstances ==
                        job.placementInstances &&
                    actualDelta == job.collisionRayPlacementInstanceDelta;
                if (!countersMatch) {
                    failed.error =
                        "recomputed collision placement differs from the planned counters";
                    return failed;
                }
            }
            else {
                placement = placeEngineCell(job, landscape.value);
            }
            return ogc::AssembleNgioLogicalCgid(
                placement,
                resolvedGeometry,
                job.coordinates,
                ogc::CgidTriangleTotalPolicy::canonicalZero,
                typeDuplicationPolicy);
        };

        const auto assemblyStarted = std::chrono::steady_clock::now();
        struct AssemblyOutcome
        {
            ogc::LogicalCgidAssemblyResult assembled;
            bool encodeOk{};
            std::string encodeError;
            // The encoded bytes are kept only for collision validation.
            std::vector<std::byte> encodedBytes;
            std::string sha256;
        };
        const auto assemblyWanted = [&](const CellJob& job) {
            return !(collisionCgidAssemblyPreflight &&
                       job.collisionRayPlacementStatus != "ready") &&
                job.placementStatus == "ready";
        };
        const auto computeAssembly = [&](CellJob& job) {
            AssemblyOutcome outcome;
            outcome.assembled = assembleJob(job, collisionCgidAssemblyPreflight);
            job.placementResult.reset();
            if (outcome.assembled) {
                auto encoded = ogc::EncodeCgid(outcome.assembled.file);
                outcome.encodeOk = static_cast<bool>(encoded);
                if (encoded) {
                    outcome.sha256 = ogc::ComputeSha256(encoded.value);
                    if (collisionCgidAssemblyPreflight) {
                        outcome.encodedBytes = std::move(encoded.value);
                    }
                } else {
                    outcome.encodeError = encoded.error;
                }
            }
            return outcome;
        };
        // Collision assembly rebuilds collision scenes and stays serial.
        std::vector<std::optional<AssemblyOutcome>> outcomes(jobs.size());
        if (!collisionCgidAssemblyPreflight) {
            std::vector<float> assembleSeconds(jobs.size(), -1.0F);
            ParallelFor(jobs.size(), threads, [&](std::size_t index) {
                if (assemblyWanted(jobs[index])) {
                    const ItemTimer timer{ assembleSeconds[index] };
                    outcomes[index] = computeAssembly(jobs[index]);
                }
            });
            phases.Items("assemble", assembleSeconds,
                [&](std::size_t index) { return CellText(jobs[index]); });
        }
        for (std::size_t index = 0; index < jobs.size(); ++index) {
            auto& job = jobs[index];
            if (collisionCgidAssemblyPreflight &&
                job.collisionRayPlacementStatus != "ready") {
                job.assemblyStatus =
                    job.collisionRayPlacementStatus == "blocked" ?
                    "blocked" : "failed";
                job.assemblyError = job.collisionRayPlacementError.empty() ?
                    "collision ray placement was not ready for assembly" :
                    job.collisionRayPlacementError;
                continue;
            }
            if (job.placementStatus != "ready") {
                continue;
            }
            job.assemblyRan = true;
            if (!outcomes[index]) {
                outcomes[index] = computeAssembly(job);
            }
            auto& outcome = *outcomes[index];
            const auto& assembled = outcome.assembled;
            job.assemblyStatus = std::string(
                LogicalCgidAssemblyStatusText(assembled.status));
            job.assemblyError = assembled.error;
            if (assembled) {
                if (!outcome.encodeOk) {
                    job.assemblyStatus = "encode-failed";
                    job.assemblyError = outcome.encodeError;
                }
                else {
                    job.assemblyTypes = assembled.counters.grassTypes;
                    job.assemblyDuplicateTypes =
                        assembled.counters.duplicateGrassTypes;
                    job.assemblySkippedAppendBatches =
                        assembled.counters.skippedAppendBatches;
                    job.assemblySkippedAppendInstances =
                        assembled.counters.skippedAppendInstances;
                    job.assemblyPatches = assembled.counters.patches;
                    job.assemblyInstances = assembled.counters.instances;
                    job.assemblyBytes = assembled.counters.measuredBytes;
                    job.assemblySha256 = outcome.sha256;
                    if (collisionCgidAssemblyPreflight) {
                        const auto validation = ValidateInMemoryCgid(
                            assembled.file,
                            outcome.encodedBytes);
                        job.assemblyMeasuredBytes =
                            validation.measuredBytes;
                        job.assemblyEncodedBytes =
                            validation.encodedBytes;
                        job.assemblyValidationStatus = validation ?
                            "passed" : "failed";
                        job.assemblyRoundTripStatus = validation.roundTrip ?
                            "passed" : "failed";
                        job.assemblyNativeEmptyPolicyEstablished = false;
                        if (!validation) {
                            job.assemblyStatus = "validation-failed";
                            job.assemblyError = validation.error;
                            job.assemblySha256.clear();
                        }
                        else {
                            job.assemblySha256 = validation.sha256;
                        }
                    }
                    else {
                        job.publicationStatus = "validated";
                        if (!selfCheck) {
                            job.assembledFile =
                                std::make_shared<const ogc::CgidFile>(
                                    std::move(outcome.assembled.file));
                        }
                    }
                }
            }
            job.placementResult.reset();
            outcomes[index].reset();
            if ((index + 1u) % 256u == 0 || index + 1u == jobs.size()) {
                const auto elapsed = SecondsSince(assemblyStarted);
                Emit(
                    "\"event\":\"progress\",\"stage\":\"assemble\","
                    "\"completed\":" + std::to_string(index + 1u) +
                    ",\"total\":" + std::to_string(jobs.size()) +
                    ",\"current_worldspace\":" +
                    JsonString(job.worldspaceEditorId) +
                    ",\"current_cell\":" +
                    JsonString(FormKeyText(job.cell)) +
                    ",\"current_x\":" +
                    std::to_string(job.coordinates[0]) +
                    ",\"current_y\":" +
                    std::to_string(job.coordinates[1]) +
                    ",\"eta_seconds\":" + std::to_string(
                        EstimateRemaining(elapsed, index + 1u, jobs.size())));
            }
        }

        if (collisionCgidAssemblyPreflight) {
            for (auto& job : jobs) {
                if (job.assemblyStatus == "ready") {
                    ++collisionCgidAssemblyReadyCells;
                    if (!CheckedAccumulate(
                            collisionCgidAssemblyTypes,
                            static_cast<std::uint64_t>(job.assemblyTypes)) ||
                        !CheckedAccumulate(
                            collisionCgidAssemblyDuplicateTypes,
                            static_cast<std::uint64_t>(
                                job.assemblyDuplicateTypes)) ||
                        !CheckedAccumulate(
                            collisionCgidAssemblyPatches,
                            static_cast<std::uint64_t>(job.assemblyPatches)) ||
                        !CheckedAccumulate(
                            collisionCgidAssemblyInstances,
                            job.assemblyInstances) ||
                        !CheckedAccumulate(
                            collisionCgidAssemblyBytes,
                            static_cast<std::uint64_t>(
                                job.assemblyEncodedBytes))) {
                        EmitError("collision CGID assembly counter overflowed");
                        return EXIT_FAILURE;
                    }
                    if (job.assemblyTypes == 0) {
                        ++collisionCgidAssemblyCellsWithEmptyOutput;
                    }
                } else if (job.assemblyStatus == "blocked") {
                    ++collisionCgidAssemblyBlockedCells;
                } else if (job.assemblyStatus != "not-requested") {
                    ++collisionCgidAssemblyFailedCells;
                    collisionCgidAssemblyOperationalFailure = true;
                    if (collisionCgidAssemblyOperationalError.empty()) {
                        collisionCgidAssemblyOperationalError =
                            "cell " + FormKeyText(job.cell) + ": " +
                            (job.assemblyError.empty() ?
                                job.assemblyStatus : job.assemblyError);
                    }
                }
            }
        }
    phases.Mark("write");
    if (generateGrass) {
        std::map<std::string, std::size_t> destinations;
        std::vector<std::size_t> skippedDuplicatePriors;
        std::size_t generationSkippedDuplicateCells = 0;
        std::size_t generationOmittedEmptyCells = 0;
        std::size_t generationOmittedNoGrassCells = 0;
        bool preflightReady = generationFailedCells == 0;
        std::size_t generationSupersededLandCells = 0;
        if (duplicateLandLastLoaded) {
            // Two LAND records under one CELL map to one leaf. At Tamriel
            // (-44,37) the engine used Dawnguard's LAND 222222 over
            // Skyrim.esm's 0028DF (experiments/engine-reference-sweep.md), so
            // the LAND from the latest-loaded plugin is kept. Inference: one
            // non-empty corpus case supports the rule.
            std::map<std::string, std::vector<std::size_t>> byLeaf;
            for (std::size_t jobIndex = 0; jobIndex < jobs.size(); ++jobIndex) {
                const auto filename = ogc::BuildGrassCacheFilename(
                    jobs[jobIndex].worldspaceEditorId,
                    jobs[jobIndex].coordinates[0],
                    jobs[jobIndex].coordinates[1]);
                if (filename) {
                    byLeaf[FoldAsciiCase(filename.filename)].push_back(jobIndex);
                }
            }
            for (const auto& [leaf, indexes] : byLeaf) {
                if (indexes.size() < 2) {
                    continue;
                }
                std::size_t latest = indexes.front();
                bool tied = false;
                for (const auto index : indexes) {
                    if (index == latest) {
                        continue;
                    }
                    if (jobs[index].winningPluginIndex >
                        jobs[latest].winningPluginIndex) {
                        latest = index;
                        tied = false;
                    } else if (jobs[index].winningPluginIndex ==
                        jobs[latest].winningPluginIndex) {
                        tied = true;
                    }
                }
                if (tied) {
                    continue;
                }
                for (const auto index : indexes) {
                    if (index == latest) {
                        continue;
                    }
                    jobs[index].publicationStatus =
                        "omitted-native-superseded-land";
                    jobs[index].publicationError =
                        "LAND " + FormKeyText(jobs[latest].landscape) +
                        " from a later plugin supplies this leaf";
                    ++generationSupersededLandCells;
                }
            }
        }
        for (std::size_t jobIndex = 0; jobIndex < jobs.size(); ++jobIndex) {
            auto& job = jobs[jobIndex];
            if (job.publicationStatus == "omitted-native-superseded-land") {
                continue;
            }
            if (job.placementStatus != "ready" ||
                job.assemblyStatus != "ready") {
                job.publicationStatus = "blocked-preflight";
                job.publicationError = job.assemblyError.empty() ?
                    job.placementError : job.assemblyError;
                ++generationFailedCells;
                generationEstimateComplete = false;
                preflightReady = false;
                continue;
            }
            if (!CheckedAccumulate(
                    generationEstimatedBytes,
                    static_cast<std::uint64_t>(job.assemblyBytes))) {
                job.publicationStatus = "size-overflow";
                job.publicationError =
                    "exact generation byte total overflowed";
                ++generationFailedCells;
                generationEstimateComplete = false;
                preflightReady = false;
                continue;
            }
            const auto filename = ogc::BuildGrassCacheFilename(
                job.worldspaceEditorId,
                job.coordinates[0],
                job.coordinates[1]);
            if (!filename) {
                job.publicationStatus = "invalid-filename";
                job.publicationError = filename.error;
                ++generationFailedCells;
                generationEstimateComplete = false;
                preflightReady = false;
                continue;
            }
            const auto [existing, inserted] = destinations.emplace(
                FoldAsciiCase(filename.filename), jobIndex);
            if (!inserted && skipDuplicateDestinations) {
                // Diagnostic opt-in: publish neither LAND for this leaf and
                // keep every other destination. The leaf is reported, never
                // silently resolved.
                const auto priorIndex = existing->second;
                job.publicationStatus = "skipped-duplicate-destination";
                job.publicationError =
                    "LAND " + FormKeyText(job.landscape) + " and LAND " +
                    FormKeyText(jobs[priorIndex].landscape) +
                    " map to one CGID leaf; native winner unverified";
                skippedDuplicatePriors.push_back(priorIndex);
                ++generationSkippedDuplicateCells;
                continue;
            }
            if (!inserted) {
                const auto& prior = jobs[existing->second];
                job.publicationStatus = "duplicate-destination";
                job.publicationError =
                    "planned LAND records " +
                    FormKeyText(prior.landscape) + " (supplied by " +
                    inputs[prior.winningPluginIndex].snapshot.Header().name +
                    ") and " + FormKeyText(job.landscape) +
                    " (supplied by " +
                    inputs[job.winningPluginIndex].snapshot.Header().name +
                    ")" +
                    " map to the same CGID leaf name";
                ++generationFailedCells;
                generationEstimateComplete = false;
                preflightReady = false;
                continue;
            }
            if (!job.rawWorldspaceFlags) {
                job.publicationStatus = "missing-worldspace-data-flags";
                job.publicationError =
                    "winning WRLD DATA flags are missing; CGID publication policy is unknown";
                ++generationFailedCells;
                generationEstimateComplete = false;
                preflightReady = false;
                continue;
            }
            if (job.unresolvedTextureLayers != 0 &&
                !allowUnverifiedMissingLtex) {
                job.publicationStatus = "unverified-missing-ltex-policy";
                job.publicationError =
                    "unresolved LAND LTEX links require explicit "
                    "--allow-unverified-missing-ltex";
                ++generationFailedCells;
                generationEstimateComplete = false;
                preflightReady = false;
                continue;
            }
            // The stock engine reference sweep (experiments/
            // engine-reference-sweep.md) wrote no leaf for 27,333 visited
            // zero-type cells and none in NoGrass worldspaces. The defaults
            // therefore omit those leaves; the opt-ins still force a file.
            const bool omitEmpty =
                job.assemblyTypes == 0 && !allowUnverifiedEmptyCgid;
            const bool omitNoGrass =
                !omitEmpty &&
                job.assemblyTypes != 0 &&
                (*job.rawWorldspaceFlags & ogc::kWorldspaceNoGrass) != 0 &&
                !allowUnverifiedNoGrassWorldspace;
            if (omitEmpty || omitNoGrass) {
                job.publicationStatus = omitEmpty ?
                    "omitted-native-empty" : "omitted-native-no-grass";
                job.publicationError.clear();
                generationEstimatedBytes -= job.assemblyBytes;
                destinations.erase(FoldAsciiCase(filename.filename));
                ++(omitEmpty ? generationOmittedEmptyCells :
                    generationOmittedNoGrassCells);
                continue;
            }
        }

        bool outputDirectoryExists = false;
        if (preflightReady) {
            std::error_code directoryError;
            const auto directoryStatus = std::filesystem::symlink_status(
                outputGrassDirectory, directoryError);
            if (!directoryError &&
                std::filesystem::exists(directoryStatus)) {
                if (std::filesystem::is_symlink(directoryStatus) ||
                    !std::filesystem::is_directory(directoryStatus)) {
                    EmitError(
                        "output Grass path exists but is not a safe directory");
                    return EXIT_FAILURE;
                }
                outputDirectoryExists = true;
            }
            else if (directoryError &&
                directoryError != std::errc::no_such_file_or_directory) {
                EmitError(
                    "could not inspect output Grass directory: " +
                    directoryError.message());
                return EXIT_FAILURE;
            }
            std::map<std::string, std::filesystem::path> existingCgidLeaves;
            if (outputDirectoryExists) {
                std::error_code iterationError;
                std::filesystem::directory_iterator iterator(
                    outputGrassDirectory, iterationError);
                const std::filesystem::directory_iterator end;
                while (!iterationError && iterator != end) {
                    const auto& entry = *iterator;
                    const auto leaf = entry.path().filename().string();
                    if (FoldAsciiCase(entry.path().extension().string()) ==
                        ".cgid") {
                        std::error_code statusError;
                        const auto status = entry.symlink_status(statusError);
                        if (statusError ||
                            !std::filesystem::is_regular_file(status)) {
                            EmitError(
                                "output contains an unsafe CGID leaf: " +
                                entry.path().string());
                            return EXIT_FAILURE;
                        }
                        if (!existingCgidLeaves.emplace(
                                FoldAsciiCase(leaf), entry.path()).second) {
                            EmitError(
                                "output contains duplicate case-folded CGID leaves: " +
                                entry.path().string());
                            return EXIT_FAILURE;
                        }
                    }
                    iterator.increment(iterationError);
                }
                if (iterationError) {
                    EmitError(
                        "could not inspect output CGID inventory: " +
                        iterationError.message());
                    return EXIT_FAILURE;
                }
            }
            for (auto& job : jobs) {
                const auto filename = ogc::BuildGrassCacheFilename(
                    job.worldspaceEditorId,
                    job.coordinates[0],
                    job.coordinates[1]);
                const auto existing = existingCgidLeaves.find(
                    FoldAsciiCase(filename.filename));
                if (existing == existingCgidLeaves.end()) {
                    continue;
                }
                if (existing->second.filename().string() !=
                    filename.filename) {
                    job.publicationStatus = "destination-case-conflict";
                    job.publicationError =
                        "existing CGID spelling differs in the Windows namespace";
                    ++generationFailedCells;
                    generationEstimateComplete = false;
                    preflightReady = false;
                }
                else if (resumeIdentical) {
                    ++resumePreflightExistingFiles;
                    const auto assembled = assembleJob(job, false);
                    if (!assembled) {
                        job.publicationStatus = "resume-preflight-assembly-failed";
                        job.publicationError = assembled.error;
                        ++generationFailedCells;
                        generationEstimateComplete = false;
                        preflightReady = false;
                        continue;
                    }
                    const auto encoded = ogc::EncodeCgid(assembled.file);
                    if (!encoded) {
                        job.publicationStatus = "resume-preflight-encode-failed";
                        job.publicationError = encoded.error;
                        ++generationFailedCells;
                        generationEstimateComplete = false;
                        preflightReady = false;
                        continue;
                    }
                    const auto identity = ogc::CompareExistingCgidFile(
                        existing->second,
                        encoded.value);
                    if (!identity) {
                        job.publicationStatus = identity.status ==
                                ogc::CgidFileIdentityStatus::mismatch ?
                            "resume-preflight-mismatch" :
                            "resume-preflight-read-failed";
                        job.publicationError = identity.error.empty() ?
                            "existing CGID is not byte-identical to canonical output" :
                            identity.error;
                        ++generationFailedCells;
                        generationEstimateComplete = false;
                        preflightReady = false;
                        continue;
                    }
                    job.preflightIdentical = true;
                    ++resumePreflightIdenticalFiles;
                    if (!CheckedAccumulate(
                            resumePreflightIdenticalBytes,
                            static_cast<std::uint64_t>(encoded.value.size()))) {
                        job.publicationStatus = "resume-preflight-size-overflow";
                        job.publicationError =
                            "resume-identical byte total overflowed";
                        ++generationFailedCells;
                        generationEstimateComplete = false;
                        preflightReady = false;
                    }
                }
                else if (!replaceExisting) {
                    job.publicationStatus = "destination-exists";
                    job.publicationError =
                        "create-new output already contains this CGID";
                    ++generationFailedCells;
                    generationEstimateComplete = false;
                    preflightReady = false;
                }
            }
            for (const auto& [foldedLeaf, path] : existingCgidLeaves) {
                if (!destinations.contains(foldedLeaf)) {
                    EmitError(
                        "output contains a stale unplanned CGID: " +
                        path.string());
                    return EXIT_FAILURE;
                }
            }
            if (resumeIdentical &&
                resumePreflightExistingFiles <= destinations.size()) {
                resumePreflightMissingFiles = destinations.size() -
                    resumePreflightExistingFiles;
            }
        }

        for (const auto priorIndex : skippedDuplicatePriors) {
            auto& prior = jobs[priorIndex];
            if (prior.publicationStatus == "skipped-duplicate-destination") {
                continue;
            }
            const auto filename = ogc::BuildGrassCacheFilename(
                prior.worldspaceEditorId,
                prior.coordinates[0],
                prior.coordinates[1]);
            if (filename) {
                destinations.erase(FoldAsciiCase(filename.filename));
            }
            prior.publicationStatus = "skipped-duplicate-destination";
            prior.publicationError =
                "LAND " + FormKeyText(prior.landscape) +
                " shares its CGID leaf with another LAND; native winner unverified";
            ++generationSkippedDuplicateCells;
        }

        if (!preflightReady) {
            for (auto& job : jobs) {
                if (job.publicationStatus == "validated") {
                    job.publicationStatus = "blocked-preflight";
                    job.publicationError =
                        "another cell or destination failed generation preflight";
                    ++generationBlockedCells;
                }
            }
        }

        Emit(
            "\"event\":\"generation-preflight\",\"cells\":" +
            std::to_string(jobs.size()) +
            ",\"unique_destinations\":" +
            std::to_string(destinations.size()) +
            ",\"skipped_duplicate_destination_cells\":" +
            std::to_string(generationSkippedDuplicateCells) +
            ",\"superseded_land_cells\":" +
            std::to_string(generationSupersededLandCells) +
            ",\"omitted_empty_cells\":" +
            std::to_string(generationOmittedEmptyCells) +
            ",\"omitted_no_grass_cells\":" +
            std::to_string(generationOmittedNoGrassCells) +
            ",\"failed_cells\":" +
            std::to_string(generationFailedCells) +
            ",\"blocked_cells\":" +
            std::to_string(generationBlockedCells) +
            ",\"preflight_identical_files\":" +
            std::to_string(resumePreflightIdenticalFiles) +
            ",\"preflight_missing_files\":" +
            std::to_string(resumePreflightMissingFiles) +
            ",\"preflight_identical_bytes\":" +
            std::to_string(resumePreflightIdenticalBytes) +
            ",\"exact_output_bytes\":" +
            (generationEstimateComplete ?
                std::to_string(generationEstimatedBytes) : "null") +
            ",\"empty_cell_policy\":" + JsonString(
                allowUnverifiedEmptyCgid ?
                    "write-four-byte-cgid-explicit-opt-in" :
                    "omit-leaf-native") +
            ",\"no_grass_worldspace_policy\":" + JsonString(
                allowUnverifiedNoGrassWorldspace ?
                    "write-nonempty-cgid-explicit-opt-in" :
                    "omit-leaf-native") +
            ",\"type_duplication_policy\":" + JsonString(std::string(
                ogc::CgidTypeDuplicationPolicyText(typeDuplicationPolicy))) +
            ",\"missing_ltex_policy\":" + JsonString(
                allowUnverifiedMissingLtex ?
                    "allow-unresolved-ltex-explicit-opt-in" :
                    "reject-unverified-missing-ltex") +
            ",\"worldspace_scope\":\"all-winning-primary-land-jobs\","
            "\"ngio_worldspace_filter_status\":\"not-applied\","
            "\"ngio_direct_task_grid_status\":" +
            std::string(ngioTaskGrid ? "\"applied\"" : "\"not-applied\""));

        if (preflightReady) {
            auto prepared = ogc::PrepareCgidOutputRun(
                outputGrassDirectory,
                resumeIdentical ? ogc::CgidOutputRunPolicy::resumeIdentical :
                (replaceExisting ? ogc::CgidOutputRunPolicy::replaceExisting :
                                   ogc::CgidOutputRunPolicy::createNew));
            if (!prepared) {
                EmitError("output Grass directory: " + prepared.error);
                return EXIT_FAILURE;
            }
            outputRun = std::move(prepared.run);
            Emit(
                "\"event\":\"output\",\"path\":" +
                JsonString(outputRun->Directory().string()) +
                ",\"directory_created\":" +
                (prepared.directoryCreated ? "true" : "false") +
                ",\"write_mode\":" + JsonString(
                    resumeIdentical ? "resume-identical" :
                    (replaceExisting ? "replace-existing" : "create-new")));
            const auto publicationStarted = std::chrono::steady_clock::now();
            // Assembled files are staged (written to a temporary file and
            // verified) in parallel, a batch ahead, then published one by one
            // in job order: a failure stops at the same job as before, and
            // the batch's other temporary files are removed.
            const auto stagedDirectly = [&](const CellJob& job) {
                return job.publicationStatus != "skipped-duplicate-destination" &&
                    !job.publicationStatus.starts_with("omitted-native-") &&
                    job.assembledFile && !(resumeIdentical && job.preflightIdentical);
            };
            std::vector<std::optional<ogc::CgidResult<ogc::StagedCgidFile>>> staged(jobs.size());
            const std::size_t stageWorkers = threads != 0 ?
                threads : std::max(1u, std::thread::hardware_concurrency());
            const std::size_t stageBatch = std::max<std::size_t>(64u, stageWorkers * 8u);
            std::size_t stagedUpTo = 0;
            // Per file: writing and checking the temporary file, then
            // publishing it; for the log only.
            std::vector<float> stageSeconds(jobs.size(), -1.0F);
            std::vector<float> commitSeconds(jobs.size(), -1.0F);
            double stageWall = 0.0;
            double commitWall = 0.0;
            for (std::size_t index = 0; index < jobs.size(); ++index) {
                if (index >= stagedUpTo) {
                    stagedUpTo = std::min(jobs.size(), index + stageBatch);
                    const auto batchStarted = std::chrono::steady_clock::now();
                    ParallelFor(stagedUpTo - index, threads, [&](std::size_t offset) {
                        const auto& stageJob = jobs[index + offset];
                        if (stagedDirectly(stageJob)) {
                            const ItemTimer timer{ stageSeconds[index + offset] };
                            staged[index + offset] = outputRun->Stage(
                                stageJob.worldspaceEditorId,
                                stageJob.coordinates[0],
                                stageJob.coordinates[1],
                                *stageJob.assembledFile,
                                ngioAppendRegenerations ? stageJob.ngioGenerations : 1u);
                        }
                    });
                    stageWall += SecondsSince(batchStarted);
                }
                auto& job = jobs[index];
                if (job.publicationStatus == "skipped-duplicate-destination" ||
                    job.publicationStatus.starts_with("omitted-native-")) {
                    continue;
                }
                if (job.assembledFile &&
                    !(resumeIdentical && job.preflightIdentical)) {
                    // Assembled and encoded once in the assemble stage.
                    const auto commitStarted = std::chrono::steady_clock::now();
                    const auto published = outputRun->Commit(
                        *staged[index],
                        job.worldspaceEditorId,
                        job.coordinates[0],
                        job.coordinates[1]);
                    staged[index].reset();
                    commitSeconds[index] = static_cast<float>(SecondsSince(commitStarted));
                    commitWall += commitSeconds[index];
                    if (published) {
                        job.publicationStatus = "published";
                        job.publishedPath =
                            (outputRun->Directory() / published.filename).string();
                    }
                    else {
                        job.publicationStatus = "write-failed";
                        job.publicationError = published.error;
                    }
                    job.assembledFile.reset();
                }
                else if (const auto assembled = assembleJob(job, false); !assembled) {
                    job.publicationStatus = "repeat-assembly-failed";
                    job.publicationError = assembled.error;
                }
                else {
                    const auto encoded = ogc::EncodeCgid(assembled.file);
                    if (!encoded) {
                        job.publicationStatus = "repeat-encode-failed";
                        job.publicationError = encoded.error;
                    }
                    else if (
                    assembled.counters.grassTypes != job.assemblyTypes ||
                    assembled.counters.duplicateGrassTypes !=
                        job.assemblyDuplicateTypes ||
                    assembled.counters.patches != job.assemblyPatches ||
                    assembled.counters.instances != job.assemblyInstances ||
                    assembled.counters.measuredBytes != job.assemblyBytes ||
                    ogc::ComputeSha256(encoded.value) !=
                        job.assemblySha256) {
                        job.publicationStatus = "repeat-mismatch";
                        job.publicationError =
                            "repeated placement/assembly changed encoded bytes";
                    }
                    else {
                        const auto published =
                            resumeIdentical && job.preflightIdentical ?
                            outputRun->ReuseIdentical(
                                job.worldspaceEditorId,
                                job.coordinates[0],
                                job.coordinates[1],
                                assembled.file) :
                            outputRun->Publish(
                                job.worldspaceEditorId,
                                job.coordinates[0],
                                job.coordinates[1],
                                assembled.file,
                                ngioAppendRegenerations ?
                                    job.ngioGenerations : 1u);
                        if (published) {
                            job.publicationStatus =
                                resumeIdentical && job.preflightIdentical ?
                                "reused-identical" : "published";
                            job.publishedPath =
                                (outputRun->Directory() /
                                    published.filename).string();
                        }
                        else {
                            job.publicationStatus = "write-failed";
                            job.publicationError = published.error;
                        }
                    }
                }
                if (job.publicationStatus != "published" &&
                    job.publicationStatus != "reused-identical") {
                    ++generationFailedCells;
                    for (std::size_t remaining = index + 1u;
                         remaining < jobs.size();
                         ++remaining) {
                        jobs[remaining].publicationStatus =
                            "blocked-after-write-failure";
                        jobs[remaining].publicationError =
                            "an earlier publication failed";
                        ++generationBlockedCells;
                    }
                    break;
                }
                const auto elapsed = SecondsSince(publicationStarted);
                const auto currentFilename = ogc::BuildGrassCacheFilename(
                    job.worldspaceEditorId,
                    job.coordinates[0],
                    job.coordinates[1]);
                Emit(
                    "\"event\":\"progress\",\"stage\":\"write\","
                    "\"completed\":" + std::to_string(index + 1u) +
                    ",\"total\":" + std::to_string(jobs.size()) +
                    ",\"current_worldspace\":" +
                    JsonString(job.worldspaceEditorId) +
                    ",\"current_cell\":" +
                    JsonString(FormKeyText(job.cell)) +
                    ",\"current_x\":" +
                    std::to_string(job.coordinates[0]) +
                    ",\"current_y\":" +
                    std::to_string(job.coordinates[1]) +
                    ",\"current_filename\":" +
                    JsonString(currentFilename.filename) +
                    ",\"bytes_written\":" + std::to_string(
                        outputRun->Progress().bytesPublished) +
                    ",\"files_attempted\":" + std::to_string(
                        outputRun->Progress().filesAttempted) +
                    ",\"files_published\":" + std::to_string(
                        outputRun->Progress().filesPublished) +
                    ",\"files_failed\":" + std::to_string(
                        outputRun->Progress().filesFailed) +
                    ",\"reused_files\":" + std::to_string(
                        outputRun->Progress().filesReused) +
                    ",\"reused_bytes\":" + std::to_string(
                        outputRun->Progress().bytesReused) +
                    ",\"files_revalidation_failed\":" + std::to_string(
                        outputRun->Progress().filesRevalidationFailed) +
                    ",\"estimated_output_bytes\":" +
                    std::to_string(generationEstimatedBytes) +
                    ",\"eta_seconds\":" + std::to_string(
                        EstimateRemaining(elapsed, index + 1u, jobs.size())));
            }
            // Staged files left after a failure, then the staging folder.
            staged.clear();
            outputRun->RemoveStaging();
            std::vector<float> fileSeconds(jobs.size(), -1.0F);
            for (std::size_t index = 0; index < jobs.size(); ++index) {
                if (commitSeconds[index] >= 0.0F) {
                    fileSeconds[index] = std::max(0.0F, stageSeconds[index]) + commitSeconds[index];
                }
            }
            phases.Items("write", fileSeconds, [&](std::size_t index) {
                return ogc::BuildGrassCacheFilename(jobs[index].worldspaceEditorId,
                    jobs[index].coordinates[0], jobs[index].coordinates[1]).filename;
            });
            phases.Part("write", "writing and checking", stageWall);
            phases.Part("write", "publishing", commitWall);
        }
    }
    }

    phases.Mark("summary");
    std::map<Key, WorldspaceSummary> worldspaces;
    for (const auto& job : jobs) {
        auto& world = worldspaces[MakeKey(job.worldspace)];
        world.key = job.worldspace;
        if (world.editorId.empty()) {
            world.editorId = job.worldspaceEditorId;
        }
        ++world.cells;
        world.grassCells += job.grassTypes != 0;
        if (!world.initialized) {
            world.minimum = job.coordinates;
            world.maximum = job.coordinates;
            world.initialized = true;
        } else {
            for (std::size_t axis = 0; axis < 2; ++axis) {
                world.minimum[axis] = (std::min)(
                    world.minimum[axis], job.coordinates[axis]);
                world.maximum[axis] = (std::max)(
                    world.maximum[axis], job.coordinates[axis]);
            }
        }
    }
    for (const auto& [key, world] : worldspaces) {
        static_cast<void>(key);
        Emit(
            "\"event\":\"worldspace\",\"form_key\":" +
            JsonString(FormKeyText(world.key)) +
            ",\"editor_id\":" + JsonString(world.editorId) +
            ",\"cells\":" + std::to_string(world.cells) +
            ",\"grass_cells\":" + std::to_string(world.grassCells) +
            ",\"min_x\":" + std::to_string(world.minimum[0]) +
            ",\"min_y\":" + std::to_string(world.minimum[1]) +
            ",\"max_x\":" + std::to_string(world.maximum[0]) +
            ",\"max_y\":" + std::to_string(world.maximum[1]));
    }
    constexpr std::size_t kWaterResolutionStatusCount = 9;
    std::array<std::size_t, kWaterResolutionStatusCount> waterStatusCounts{};
    std::size_t invalidCacheFilenames = 0;
    std::size_t overwrittenBaseLayers = 0;
    std::size_t overwrittenAlphaLayers = 0;
    std::size_t inactiveAlphaAnchorLinks = 0;
    std::size_t selectedAnchorGrassLinks = 0;
    std::size_t perTextureCappedAnchorLinks = 0;
    std::size_t totalCappedAnchorLinks = 0;
    std::size_t cappedGrassCells = 0;
    std::size_t placementReadyCells = 0;
    std::size_t placementFailedCells = 0;
    std::size_t unresolvedTextureLayersTotal = 0;
    std::size_t unresolvedTextureCells = 0;
    std::uint64_t placementCandidates = 0;
    std::uint64_t placementInstances = 0;
    std::uint64_t placementPayloadBytes = 0;
    std::uint64_t placementSceneQueries = 0;
    std::uint64_t placementSceneAcceptedUnchanged = 0;
    std::uint64_t placementSceneRejected = 0;
    std::uint64_t placementSceneRelocated = 0;
    std::uint64_t placementSceneUnsupported = 0;
    std::uint64_t placementSceneErrors = 0;
    std::size_t collisionSceneReadyCells = 0;
    std::size_t collisionSceneMissingPhysicalCells = 0;
    std::size_t collisionSceneUnsupportedIdentityCells = 0;
    std::size_t collisionSceneIncompleteCells = 0;
    std::size_t collisionSceneUnsupportedLayerCells = 0;
    std::size_t collisionSceneResourceLimitCells = 0;
    std::size_t collisionSceneAllocationFailureCells = 0;
    std::size_t collisionSceneInvalidCells = 0;
    std::size_t collisionScenePhysicalBlockedCells = 0;
    std::size_t collisionSceneAssetUnavailableCells = 0;
    std::size_t collisionSceneOwnerUnavailableCells = 0;
    std::uint64_t collisionSceneReferences = 0;
    std::uint64_t collisionSceneDirectCandidates = 0;
    std::uint64_t collisionSceneNormalizedReferences = 0;
    std::uint64_t collisionSceneTriangles = 0;
    std::uint64_t collisionSceneBodies = 0;
    std::uint64_t collisionSceneRetainedBytes = 0;
    std::uint32_t collisionSceneBlockerMask = 0;
    std::uint64_t collisionSceneProviderReadyCells = 0;
    std::uint64_t collisionSceneProviderScenes = 0;
    std::uint64_t collisionSceneProviderQueryWorkspace = 0;
    std::size_t collisionRayPlacementReadyCells = 0;
    std::size_t collisionRayPlacementBlockedCells = 0;
    std::size_t collisionRayPlacementFailedCells = 0;
    std::uint64_t collisionRayPlacementCandidates = 0;
    std::uint64_t collisionRayPlacementSceneQueries = 0;
    std::uint64_t collisionRayPlacementAcceptedUnchanged = 0;
    std::uint64_t collisionRayPlacementAcceptedInstances = 0;
    std::uint64_t collisionRayPlacementRejected = 0;
    std::uint64_t collisionRayPlacementRelocated = 0;
    std::uint64_t collisionRayPlacementUnsupported = 0;
    std::uint64_t collisionRayPlacementErrors = 0;
    std::uint64_t collisionRayPlacementBaselineAcceptedInstances = 0;
    std::optional<std::int64_t> collisionRayPlacementInstanceDelta;
    bool collisionRayPlacementDeltaComplete = true;
    bool collisionSceneOperationalFailure = false;
    std::string collisionSceneOperationalError;
    for (const auto& job : jobs) {
        const auto waterStatusIndex =
            static_cast<std::size_t>(job.waterResolution.status);
        if (waterStatusIndex < waterStatusCounts.size()) {
            ++waterStatusCounts[waterStatusIndex];
        }
        if (!CheckedAccumulate(
                overwrittenBaseLayers, job.overwrittenBaseLayers) ||
            !CheckedAccumulate(
                overwrittenAlphaLayers, job.overwrittenAlphaLayers) ||
            !CheckedAccumulate(
                inactiveAlphaAnchorLinks, job.inactiveAlphaAnchorLinks) ||
            !CheckedAccumulate(
                selectedAnchorGrassLinks, job.selectedAnchorGrassLinks) ||
            !CheckedAccumulate(
                perTextureCappedAnchorLinks,
                job.perTextureCappedAnchorLinks) ||
            !CheckedAccumulate(
                totalCappedAnchorLinks, job.totalCappedAnchorLinks) ||
            !CheckedAccumulate(
                unresolvedTextureLayersTotal,
                job.unresolvedTextureLayers) ||
            !CheckedAccumulate(
                unresolvedTextureCells,
                std::size_t{ job.unresolvedTextureLayers != 0 }) ||
            !CheckedAccumulate(
                cappedGrassCells,
                std::size_t{
                    job.perTextureCappedAnchorLinks != 0 ||
                    job.totalCappedAnchorLinks != 0 }) ||
            !CheckedAccumulate(
                placementReadyCells,
                std::size_t{ job.placementStatus == "ready" }) ||
            !CheckedAccumulate(
                placementFailedCells,
                std::size_t{
                    compileBaseLand && job.placementStatus != "ready" }) ||
            !CheckedAccumulate(
                placementCandidates, job.placementCandidates) ||
            !CheckedAccumulate(
                placementSceneQueries, job.placementSceneQueries) ||
            !CheckedAccumulate(
                placementSceneAcceptedUnchanged,
                job.placementSceneAcceptedUnchanged) ||
            !CheckedAccumulate(
                placementSceneRejected, job.placementSceneRejected) ||
            !CheckedAccumulate(
                placementSceneRelocated, job.placementSceneRelocated) ||
            !CheckedAccumulate(
                placementSceneUnsupported,
                job.placementSceneUnsupported) ||
            !CheckedAccumulate(
                placementSceneErrors, job.placementSceneErrors) ||
            !CheckedAccumulate(
                placementInstances, job.placementInstances) ||
            !CheckedAccumulate(
                placementPayloadBytes, job.placementPayloadBytes)) {
            EmitError("compile-plan aggregate counter overflowed");
            return EXIT_FAILURE;
        }
        if (collisionScenePreflight) {
            if (!CheckedAccumulate(
                    collisionSceneReferences,
                    static_cast<std::uint64_t>(job.collisionSceneReferences)) ||
                !CheckedAccumulate(
                    collisionSceneDirectCandidates,
                    static_cast<std::uint64_t>(
                        job.collisionSceneDirectCandidates)) ||
                !CheckedAccumulate(
                    collisionSceneNormalizedReferences,
                    static_cast<std::uint64_t>(
                        job.collisionSceneNormalizedReferences)) ||
                !CheckedAccumulate(
                    collisionSceneTriangles,
                    static_cast<std::uint64_t>(job.collisionSceneTriangles)) ||
                !CheckedAccumulate(
                    collisionSceneBodies,
                    static_cast<std::uint64_t>(job.collisionSceneBodies)) ||
                !CheckedAccumulate(
                    collisionSceneRetainedBytes,
                    static_cast<std::uint64_t>(
                        job.collisionSceneRetainedBytes))) {
                EmitError("collision scene preflight counter overflowed");
                return EXIT_FAILURE;
            }
            if (job.collisionSceneProviderReady &&
                (!CheckedAccumulate(
                    collisionSceneProviderReadyCells, std::uint64_t{ 1u }) ||
                 !CheckedAccumulate(
                    collisionSceneProviderScenes,
                    static_cast<std::uint64_t>(
                        job.collisionSceneProviderSceneCount)) ||
                 !CheckedAccumulate(
                    collisionSceneProviderQueryWorkspace,
                    static_cast<std::uint64_t>(
                        job.collisionSceneProviderQueryWorkspace)))) {
                EmitError("collision provider summary counter overflowed");
                return EXIT_FAILURE;
            }
            if (job.collisionSceneStatus == "ready") {
                ++collisionSceneReadyCells;
            } else if (job.collisionSceneStatus == "missing-physical-cell") {
                ++collisionSceneMissingPhysicalCells;
            } else if (job.collisionSceneStatus == "unsupported-cell-identity") {
                ++collisionSceneUnsupportedIdentityCells;
            } else if (job.collisionSceneStatus ==
                       "incomplete-direct-references") {
                ++collisionSceneIncompleteCells;
            } else if (job.collisionSceneStatus ==
                       "unsupported-collision-layer") {
                ++collisionSceneUnsupportedLayerCells;
            } else if (job.collisionSceneStatus == "resource-limit") {
                ++collisionSceneResourceLimitCells;
            } else if (job.collisionSceneStatus == "allocation-failure") {
                ++collisionSceneAllocationFailureCells;
            } else if (job.collisionSceneStatus == "invalid-input") {
                ++collisionSceneInvalidCells;
            }
            if (job.collisionSceneStatus == "invalid-input" ||
                job.collisionSceneStatus == "resource-limit" ||
                job.collisionSceneStatus == "allocation-failure") {
                collisionSceneOperationalFailure = true;
                if (collisionSceneOperationalError.empty()) {
                    collisionSceneOperationalError =
                        "cell " + FormKeyText(job.cell) + ": " +
                        (job.collisionSceneError.empty() ?
                            job.collisionSceneStatus : job.collisionSceneError);
                }
            }
            if (job.collisionSceneReferenceStatus == "physical-blocked") {
                ++collisionScenePhysicalBlockedCells;
            } else if (job.collisionSceneReferenceStatus ==
                       "asset-unavailable") {
                ++collisionSceneAssetUnavailableCells;
            } else if (job.collisionSceneReferenceStatus ==
                       "owner-unavailable") {
                ++collisionSceneOwnerUnavailableCells;
            }
            collisionSceneBlockerMask |= job.collisionSceneUnresolvedBlockers;
            if (collisionRayPlacementPreflight) {
                if (job.collisionRayPlacementStatus == "ready") {
                    ++collisionRayPlacementReadyCells;
                } else if (job.collisionRayPlacementStatus == "blocked") {
                    ++collisionRayPlacementBlockedCells;
                } else if (job.collisionRayPlacementStatus != "not-requested") {
                    ++collisionRayPlacementFailedCells;
                    collisionSceneOperationalFailure = true;
                    if (collisionSceneOperationalError.empty()) {
                        collisionSceneOperationalError =
                            "cell " + FormKeyText(job.cell) + ": " +
                            (job.collisionRayPlacementError.empty() ?
                                job.collisionRayPlacementStatus :
                                job.collisionRayPlacementError);
                    }
                }
                if (!CheckedAccumulate(
                        collisionRayPlacementCandidates,
                        job.collisionRayPlacementCandidates) ||
                    !CheckedAccumulate(
                        collisionRayPlacementSceneQueries,
                        job.collisionRayPlacementSceneQueries) ||
                    !CheckedAccumulate(
                        collisionRayPlacementAcceptedUnchanged,
                        job.collisionRayPlacementAcceptedUnchanged) ||
                    !CheckedAccumulate(
                        collisionRayPlacementAcceptedInstances,
                        job.collisionRayPlacementAcceptedInstances) ||
                    !CheckedAccumulate(
                        collisionRayPlacementRejected,
                        job.collisionRayPlacementRejected) ||
                    !CheckedAccumulate(
                        collisionRayPlacementRelocated,
                        job.collisionRayPlacementRelocated) ||
                    !CheckedAccumulate(
                        collisionRayPlacementUnsupported,
                        job.collisionRayPlacementUnsupported) ||
                    !CheckedAccumulate(
                        collisionRayPlacementErrors,
                        job.collisionRayPlacementErrors)) {
                    EmitError("collision ray placement counter overflowed");
                    return EXIT_FAILURE;
                }
                if (job.collisionRayPlacementStatus == "ready") {
                    if (!job.collisionRayPlacementBaselineAcceptedInstances ||
                        !job.collisionRayPlacementInstanceDelta) {
                        collisionRayPlacementDeltaComplete = false;
                        ++collisionRayPlacementFailedCells;
                        collisionSceneOperationalFailure = true;
                        if (collisionSceneOperationalError.empty()) {
                            collisionSceneOperationalError =
                                "ready collision ray placement lacks a bounded baseline delta";
                        }
                    } else if (
                        !CheckedAccumulate(
                            collisionRayPlacementBaselineAcceptedInstances,
                            *job.collisionRayPlacementBaselineAcceptedInstances)) {
                        EmitError("collision ray placement delta overflowed");
                        return EXIT_FAILURE;
                    } else if (!collisionRayPlacementInstanceDelta) {
                        collisionRayPlacementInstanceDelta =
                            *job.collisionRayPlacementInstanceDelta;
                    } else if (!CheckedSignedAccumulate(
                                   *collisionRayPlacementInstanceDelta,
                                   *job.collisionRayPlacementInstanceDelta)) {
                        EmitError("collision ray placement delta overflowed");
                        return EXIT_FAILURE;
                    }
                }
            }
        }
        const auto cacheFilename = ogc::BuildGrassCacheFilename(
            job.worldspaceEditorId,
            job.coordinates[0],
            job.coordinates[1]);
        invalidCacheFilenames += !cacheFilename;
        Emit(
            "\"event\":\"cell\",\"worldspace\":" +
            JsonString(FormKeyText(job.worldspace)) +
            ",\"worldspace_editor_id\":" +
            JsonString(job.worldspaceEditorId) +
            ",\"cell\":" + JsonString(FormKeyText(job.cell)) +
            ",\"landscape\":" + JsonString(FormKeyText(job.landscape)) +
            ",\"x\":" + std::to_string(job.coordinates[0]) +
            ",\"y\":" + std::to_string(job.coordinates[1]) +
            ",\"cache_filename\":" +
            (cacheFilename ? JsonString(cacheFilename.filename) : "null") +
            ",\"cache_filename_status\":" +
            JsonString(cacheFilename ? "ready" : cacheFilename.error) +
            ",\"raw_cell_flags\":" + JsonUnsigned(job.cellFlags) +
            ",\"raw_worldspace_flags\":" +
            JsonUnsigned(job.rawWorldspaceFlags) +
            ",\"raw_cell_water_level\":" + JsonFloat(job.cellWaterLevel) +
            ",\"raw_worldspace_default_water_height\":" +
            JsonFloat(job.worldspaceDefaultWaterHeight) +
            ",\"raw_worldspace_parent_form_id\":" +
            JsonUnsigned(job.rawWorldspaceParentFormId) +
            ",\"raw_worldspace_parent_flags\":" +
            JsonUnsigned(job.rawWorldspaceParentFlags) +
            ",\"resolved_worldspace_parent\":" +
            JsonFormKey(job.resolvedWorldspaceParent) +
            ",\"effective_water_level\":" +
            JsonFloat(job.waterResolution.waterHeight) +
            ",\"water_resolution_status\":" +
            JsonString(WaterResolutionStatusText(
                job.waterResolution.status)) +
            ",\"water_source_worldspace\":" +
            JsonFormKey(job.waterSourceWorldspace) +
            ",\"layers\":" + std::to_string(job.layerCount) +
            ",\"has_heights\":" + (job.hasHeights ? "true" : "false") +
            ",\"has_normals\":" + (job.hasNormals ? "true" : "false") +
            ",\"has_colors\":" + (job.hasColors ? "true" : "false") +
            ",\"grass_texture_layers\":" +
            std::to_string(job.grassTextureLayers) +
            ",\"grass_types\":" + std::to_string(job.grassTypes) +
            ",\"grass_links\":" + std::to_string(job.grassLinks) +
            ",\"unresolved_texture_layers\":" +
            std::to_string(job.unresolvedTextureLayers) +
            ",\"unresolved_texture_form_keys\":" +
            JsonFormKeyList(job.unresolvedTextureKeys) +
            ",\"effective_texture_slots\":" +
            std::to_string(job.effectiveTextureSlots) +
            ",\"overwritten_base_layers\":" +
            std::to_string(job.overwrittenBaseLayers) +
            ",\"overwritten_alpha_layers\":" +
            std::to_string(job.overwrittenAlphaLayers) +
            ",\"dropped_texture_layers\":" +
            std::to_string(
                job.overwrittenBaseLayers + job.overwrittenAlphaLayers) +
            ",\"grass_anchors\":" + std::to_string(job.grassAnchors) +
            ",\"active_anchor_texture_slots\":" +
            std::to_string(job.activeAnchorTextureSlots) +
            ",\"inactive_alpha_anchor_texture_slots\":" +
            std::to_string(job.inactiveAlphaAnchorTextureSlots) +
            ",\"inactive_alpha_anchor_links\":" +
            std::to_string(job.inactiveAlphaAnchorLinks) +
            ",\"selected_anchor_grass_links\":" +
            std::to_string(job.selectedAnchorGrassLinks) +
            ",\"per_texture_capped_anchor_links\":" +
            std::to_string(job.perTextureCappedAnchorLinks) +
            ",\"total_capped_anchor_links\":" +
            std::to_string(job.totalCappedAnchorLinks) +
            ",\"grass_link_selection_status\":" +
            JsonString(GrassLinkSelectionStatusText(job)) +
            ",\"placement_status\":" +
            JsonString(job.placementStatus) +
            ",\"placement_error\":" +
            (job.placementError.empty() ? "null" :
                JsonString(job.placementError)) +
            ",\"placement_types\":" +
            std::to_string(job.placementTypes) +
            ",\"placement_parameter_batches\":" +
            std::to_string(job.placementParameterBatches) +
            ",\"placement_candidates\":" +
            std::to_string(job.placementCandidates) +
            ",\"placement_density_passes\":" +
            std::to_string(job.placementDensityPasses) +
            ",\"placement_water_rejected\":" +
            std::to_string(job.placementWaterRejected) +
            ",\"placement_slope_rejected\":" +
            std::to_string(job.placementSlopeRejected) +
            ",\"placement_scene_queries\":" +
            std::to_string(job.placementSceneQueries) +
            ",\"placement_scene_accepted_unchanged\":" +
            std::to_string(job.placementSceneAcceptedUnchanged) +
            ",\"placement_scene_rejected\":" +
            std::to_string(job.placementSceneRejected) +
            ",\"placement_scene_relocated\":" +
            std::to_string(job.placementSceneRelocated) +
            ",\"placement_scene_unsupported\":" +
            std::to_string(job.placementSceneUnsupported) +
            ",\"placement_scene_errors\":" +
            std::to_string(job.placementSceneErrors) +
            ",\"placement_instances\":" +
            std::to_string(job.placementInstances) +
            ",\"placement_payload_bytes\":" +
            std::to_string(job.placementPayloadBytes) +
            ",\"placement_type_summaries\":" +
            PlacementTypeSummariesJson(job.placementTypeSummaries) +
            ",\"assembly_status\":" + JsonString(job.assemblyStatus) +
            ",\"assembly_error\":" +
            (job.assemblyError.empty() ? "null" :
                JsonString(job.assemblyError)) +
            ",\"assembly_types\":" +
            std::to_string(job.assemblyTypes) +
            ",\"assembly_duplicate_types\":" +
            std::to_string(job.assemblyDuplicateTypes) +
            ",\"assembly_skipped_append_batches\":" +
            std::to_string(job.assemblySkippedAppendBatches) +
            ",\"assembly_skipped_append_instances\":" +
            std::to_string(job.assemblySkippedAppendInstances) +
            ",\"assembly_patches\":" +
            std::to_string(job.assemblyPatches) +
            ",\"assembly_instances\":" +
            std::to_string(job.assemblyInstances) +
            ",\"assembly_bytes\":" +
            std::to_string(job.assemblyBytes) +
            ",\"assembly_sha256\":" +
            (job.assemblySha256.empty() ? "null" :
                JsonString(job.assemblySha256)) +
            (collisionCgidAssemblyPreflight ?
                std::string(",\"collision_cgid_assembly_requested\":true") +
                ",\"collision_cgid_assembly_ran\":" +
                (job.assemblyRan ? "true" : "false") +
                ",\"collision_cgid_assembly_policy\":\"project-normalized-collision-logical-cgid\""
                ",\"collision_cgid_assembly_measured_bytes\":" +
                std::to_string(job.assemblyMeasuredBytes) +
                ",\"collision_cgid_assembly_encoded_bytes\":" +
                std::to_string(job.assemblyEncodedBytes) +
                ",\"collision_cgid_assembly_validation_status\":" +
                JsonString(job.assemblyValidationStatus) +
                ",\"collision_cgid_assembly_round_trip_status\":" +
                JsonString(job.assemblyRoundTripStatus) +
                ",\"collision_cgid_assembly_native_empty_policy_established\":false"
                ",\"collision_cgid_assembly_publication_authorized\":false"
                ",\"collision_cgid_assembly_output_written\":false" :
                std::string{}) +
            ",\"publication_status\":" +
            JsonString(job.publicationStatus) +
            ",\"publication_error\":" +
            (job.publicationError.empty() ? "null" :
                JsonString(job.publicationError)) +
            ",\"published_path\":" +
            (job.publishedPath.empty() ? "null" :
                JsonString(job.publishedPath)) +
            (collisionScenePreflight ?
                ",\"collision_scene_result\":" +
                JsonString(job.collisionSceneProviderReady ?
                    "project-normalized-direct-slice-provider" : "not-ready") +
                ",\"collision_scene_provider_result\":" +
                JsonString(job.collisionSceneProviderReady ?
                    "project-normalized-direct-slice-provider" : "not-ready") +
                ",\"collision_scene_status\":" +
                JsonString(job.collisionSceneStatus) +
                ",\"collision_scene_reference_status\":" +
                JsonString(job.collisionSceneReferenceStatus) +
                ",\"collision_scene_error\":" +
                (job.collisionSceneError.empty() ? "null" :
                    JsonString(job.collisionSceneError)) +
                ",\"collision_scene_native_complete\":" +
                (job.collisionSceneNativeComplete ? "true" : "false") +
                ",\"collision_scene_unresolved_blockers\":" +
                std::to_string(job.collisionSceneUnresolvedBlockers) +
                ",\"collision_scene_references\":" +
                std::to_string(job.collisionSceneReferences) +
                ",\"collision_scene_excluded_non_direct_references\":" +
                std::to_string(job.collisionSceneExcludedNonDirectReferences) +
                ",\"collision_scene_direct_candidates\":" +
                std::to_string(job.collisionSceneDirectCandidates) +
                ",\"collision_scene_normalized_references\":" +
                std::to_string(job.collisionSceneNormalizedReferences) +
                ",\"collision_scene_triangles\":" +
                std::to_string(job.collisionSceneTriangles) +
                ",\"collision_scene_bodies\":" +
                std::to_string(job.collisionSceneBodies) +
                ",\"collision_scene_retained_bytes\":" +
                std::to_string(job.collisionSceneRetainedBytes) +
                ",\"collision_scene_provider_ready\":" +
                (job.collisionSceneProviderReady ? "true" : "false") +
                ",\"collision_scene_provider_scene_count\":" +
                std::to_string(job.collisionSceneProviderSceneCount) +
                ",\"collision_scene_provider_query_workspace\":" +
                std::to_string(job.collisionSceneProviderQueryWorkspace) +
                (collisionRayPlacementPreflight ?
                    ",\"collision_ray_placement_policy\":" +
                    JsonString(CollisionPlacementPolicy(collisionRaySettings)) + ","
                    "\"collision_ray_placement_native_complete\":false,"
                    "\"collision_ray_placement_equivalence_established\":false,"
                    "\"collision_ray_placement_status\":" +
                    JsonString(job.collisionRayPlacementStatus) +
                    ",\"collision_ray_placement_error\":" +
                    (job.collisionRayPlacementError.empty() ? "null" :
                        JsonString(job.collisionRayPlacementError)) +
                    ",\"collision_ray_placement_ran\":" +
                    (job.collisionRayPlacementRan ? "true" : "false") +
                    CollisionRaySettingsJson(collisionRaySettings) +
                    ",\"collision_ray_candidates\":" +
                    std::to_string(job.collisionRayPlacementCandidates) +
                    ",\"collision_ray_scene_queries\":" +
                    std::to_string(job.collisionRayPlacementSceneQueries) +
                    ",\"collision_ray_accepted_unchanged\":" +
                    std::to_string(job.collisionRayPlacementAcceptedUnchanged) +
                    ",\"collision_ray_accepted_instances\":" +
                    std::to_string(job.collisionRayPlacementAcceptedInstances) +
                    ",\"collision_ray_baseline_accepted_instances\":" +
                    (job.collisionRayPlacementBaselineAcceptedInstances ?
                        std::to_string(
                            *job.collisionRayPlacementBaselineAcceptedInstances) :
                        "null") +
                    ",\"collision_ray_rejected\":" +
                    std::to_string(job.collisionRayPlacementRejected) +
                    ",\"collision_ray_relocated\":" +
                    std::to_string(job.collisionRayPlacementRelocated) +
                    ",\"collision_ray_unsupported\":" +
                    std::to_string(job.collisionRayPlacementUnsupported) +
                    ",\"collision_ray_errors\":" +
                    std::to_string(job.collisionRayPlacementErrors) +
                    ",\"collision_ray_accepted_instance_delta\":" +
                    JsonSigned(job.collisionRayPlacementInstanceDelta) :
                    std::string{}) :
                std::string{}));
    }
    const auto generationHasFailures =
        generationFailedCells != 0 || generationBlockedCells != 0;
    std::string_view generationEstimateStatus = "exact-published";
    if (!generationEstimateComplete) {
        generationEstimateStatus = "incomplete-preflight";
    }
    else if (generationHasFailures) {
        generationEstimateStatus = outputRun &&
                outputRun->Progress().filesPublished != 0 ?
            "exact-publication-partial" :
            "exact-preflight-publication-blocked";
    }
    else if (resumeIdentical && outputRun &&
             outputRun->Progress().filesReused != 0) {
        generationEstimateStatus =
            outputRun->Progress().filesPublished != 0 ?
            "exact-published-and-resumed" : "exact-resumed";
    }
    Emit(
        "\"event\":\"water-resolution\",\"resolved_cell\":" +
        std::to_string(waterStatusCounts[static_cast<std::size_t>(
            ogc::WaterResolutionStatus::resolvedCell)]) +
        ",\"resolved_worldspace\":" +
        std::to_string(waterStatusCounts[static_cast<std::size_t>(
            ogc::WaterResolutionStatus::resolvedWorldspace)]) +
        ",\"no_water\":" +
        std::to_string(waterStatusCounts[static_cast<std::size_t>(
            ogc::WaterResolutionStatus::noWater)]) +
        ",\"interior\":" +
        std::to_string(waterStatusCounts[static_cast<std::size_t>(
            ogc::WaterResolutionStatus::interior)]) +
        ",\"missing_cell_flags\":" +
        std::to_string(waterStatusCounts[static_cast<std::size_t>(
            ogc::WaterResolutionStatus::missingCellFlags)]) +
        ",\"missing_worldspace\":" +
        std::to_string(waterStatusCounts[static_cast<std::size_t>(
            ogc::WaterResolutionStatus::missingWorldspace)]) +
        ",\"missing_parent\":" +
        std::to_string(waterStatusCounts[static_cast<std::size_t>(
            ogc::WaterResolutionStatus::missingParent)]) +
        ",\"missing_worldspace_default\":" +
        std::to_string(waterStatusCounts[static_cast<std::size_t>(
            ogc::WaterResolutionStatus::missingWorldspaceDefault)]) +
        ",\"parent_cycle\":" +
        std::to_string(waterStatusCounts[static_cast<std::size_t>(
            ogc::WaterResolutionStatus::parentCycle)]));
    if (collisionScenePreflight) {
        Emit(
            "\"event\":\"collision-scene-preflight-summary\","
            "\"result\":" + JsonString(
                collisionRayPlacementPreflight ?
                    CollisionPlacementPolicy(collisionRaySettings) + "-preflight" :
                    "project-normalized-direct-slice-provider-preflight") +
            ","
            "\"outcome\":" + JsonString(
                collisionSceneOperationalFailure ? "failed" : "completed") +
            ",\"operational_failure\":" +
            (collisionSceneOperationalFailure ? "true" : "false") +
            ",\"failure_reason\":" +
            (collisionSceneOperationalError.empty() ? "null" :
                JsonString(collisionSceneOperationalError)) + ","
            "\"native_scene_complete\":false,"
            "\"cells_total\":" + std::to_string(jobs.size()) +
            ",\"ready_cells\":" +
            std::to_string(collisionSceneReadyCells) +
            ",\"missing_physical_cells\":" +
            std::to_string(collisionSceneMissingPhysicalCells) +
            ",\"unsupported_identity_cells\":" +
            std::to_string(collisionSceneUnsupportedIdentityCells) +
            ",\"incomplete_cells\":" +
            std::to_string(collisionSceneIncompleteCells) +
            ",\"unsupported_collision_layer_cells\":" +
            std::to_string(collisionSceneUnsupportedLayerCells) +
            ",\"resource_limit_cells\":" +
            std::to_string(collisionSceneResourceLimitCells) +
            ",\"allocation_failure_cells\":" +
            std::to_string(collisionSceneAllocationFailureCells) +
            ",\"invalid_cells\":" +
            std::to_string(collisionSceneInvalidCells) +
            ",\"physical_blocked_cells\":" +
            std::to_string(collisionScenePhysicalBlockedCells) +
            ",\"asset_unavailable_cells\":" +
            std::to_string(collisionSceneAssetUnavailableCells) +
            ",\"owner_unavailable_cells\":" +
            std::to_string(collisionSceneOwnerUnavailableCells) +
            ",\"references\":" +
            std::to_string(collisionSceneReferences) +
            ",\"direct_candidates\":" +
            std::to_string(collisionSceneDirectCandidates) +
            ",\"normalized_references\":" +
            std::to_string(collisionSceneNormalizedReferences) +
            ",\"triangles\":" +
            std::to_string(collisionSceneTriangles) +
            ",\"bodies\":" +
            std::to_string(collisionSceneBodies) +
            ",\"retained_bytes\":" +
            std::to_string(collisionSceneRetainedBytes) +
            ",\"provider_ready_cells\":" +
            std::to_string(collisionSceneProviderReadyCells) +
            ",\"provider_scenes\":" +
            std::to_string(collisionSceneProviderScenes) +
            ",\"provider_query_workspace\":" +
            std::to_string(collisionSceneProviderQueryWorkspace) +
            ",\"unresolved_blocker_mask\":" +
            std::to_string(collisionSceneBlockerMask) +
            (collisionRayPlacementPreflight ?
                ",\"collision_ray_placement_policy\":" +
                JsonString(CollisionPlacementPolicy(collisionRaySettings)) + ","
                "\"collision_ray_placement_native_complete\":false,"
                "\"collision_ray_placement_equivalence_established\":false" +
                CollisionRaySettingsJson(collisionRaySettings) +
                ",\"ray_ready_cells\":" +
                std::to_string(collisionRayPlacementReadyCells) +
                ",\"ray_blocked_cells\":" +
                std::to_string(collisionRayPlacementBlockedCells) +
                ",\"ray_failed_cells\":" +
                std::to_string(collisionRayPlacementFailedCells) +
                ",\"ray_candidates\":" +
                std::to_string(collisionRayPlacementCandidates) +
                ",\"ray_scene_queries\":" +
                std::to_string(collisionRayPlacementSceneQueries) +
                ",\"ray_accepted_unchanged\":" +
                std::to_string(collisionRayPlacementAcceptedUnchanged) +
                ",\"ray_accepted_instances\":" +
                std::to_string(collisionRayPlacementAcceptedInstances) +
                ",\"ray_baseline_accepted_instances\":" +
                std::to_string(collisionRayPlacementBaselineAcceptedInstances) +
                ",\"ray_accepted_instance_delta\":" +
                (collisionRayPlacementDeltaComplete &&
                        collisionRayPlacementReadyCells != 0 &&
                        collisionRayPlacementInstanceDelta ?
                    std::to_string(*collisionRayPlacementInstanceDelta) :
                    "null") +
                ",\"ray_rejected\":" +
                std::to_string(collisionRayPlacementRejected) +
                ",\"ray_relocated\":" +
                std::to_string(collisionRayPlacementRelocated) +
                ",\"ray_unsupported\":" +
                std::to_string(collisionRayPlacementUnsupported) +
                ",\"ray_errors\":" +
                std::to_string(collisionRayPlacementErrors) :
                std::string{}));
        Emit(
            "\"event\":\"collision-scene-preflight-outcome\","
            "\"outcome\":" + JsonString(
                collisionSceneOperationalFailure ? "failed" : "completed") +
            ",\"status\":" + JsonString(
                collisionSceneOperationalFailure ? "operational-failure" :
                    "diagnostic-complete") +
            ",\"native_scene_complete\":false,\"error\":" +
            (collisionSceneOperationalError.empty() ? "null" :
                JsonString(collisionSceneOperationalError)));
        if (collisionSceneOperationalFailure &&
            !collisionCgidAssemblyPreflight) {
            return EXIT_FAILURE;
        }
    }
    if (collisionCgidAssemblyPreflight) {
        if (collisionSceneOperationalFailure &&
            !collisionCgidAssemblyOperationalFailure) {
            collisionCgidAssemblyOperationalFailure = true;
            collisionCgidAssemblyOperationalError =
                collisionSceneOperationalError.empty() ?
                "collision scene preflight was operationally failed" :
                collisionSceneOperationalError;
        }
        Emit(
            "\"event\":\"collision-cgid-assembly-summary\","
            "\"policy\":\"project-normalized-collision-logical-cgid\","
            "\"outcome\":" + JsonString(
                collisionCgidAssemblyOperationalFailure ? "failed" :
                    "completed") +
            ",\"status\":" + JsonString(
                collisionCgidAssemblyOperationalFailure ?
                    "operational-failure" : "diagnostic-complete") +
            ",\"publication_authorized\":false,"
            "\"output_written\":false,"
            "\"native_scene_complete\":false,"
            "\"equivalence_established\":false,"
            "\"native_empty_policy_established\":false,"
            "\"ready_cells\":" +
            std::to_string(collisionCgidAssemblyReadyCells) +
            ",\"blocked_cells\":" +
            std::to_string(collisionCgidAssemblyBlockedCells) +
            ",\"failed_cells\":" +
            std::to_string(collisionCgidAssemblyFailedCells) +
            ",\"grass_types\":" +
            std::to_string(collisionCgidAssemblyTypes) +
            ",\"duplicate_types\":" +
            std::to_string(collisionCgidAssemblyDuplicateTypes) +
            ",\"patches\":" +
            std::to_string(collisionCgidAssemblyPatches) +
            ",\"instances\":" +
            std::to_string(collisionCgidAssemblyInstances) +
            ",\"encoded_bytes\":" +
            std::to_string(collisionCgidAssemblyBytes) +
            ",\"empty_output_cells\":" +
            std::to_string(collisionCgidAssemblyCellsWithEmptyOutput) +
            ",\"error\":" +
            (collisionCgidAssemblyOperationalError.empty() ? "null" :
                JsonString(collisionCgidAssemblyOperationalError)));
        if (collisionCgidAssemblyOperationalFailure) {
            return EXIT_FAILURE;
        }
    }
    for (const auto& [world, entry] : missingHeightLandByWorld) {
        Emit(
            "\"event\":\"missing-height-land-worldspace\",\"worldspace\":" +
            JsonString(FormKeyText(ogc::FormKey{ world.first, world.second })) +
            ",\"cells\":" + std::to_string(entry.first) +
            ",\"default_land_height\":" + JsonFloat(entry.second));
    }
    if (missingHeightLandCells != 0u || missingHeightLandUnresolved != 0u) {
        Emit(
            "\"event\":\"missing-height-land\",\"initialized_cells\":" +
            std::to_string(missingHeightLandCells.load()) +
            ",\"unresolved_default_cells\":" +
            std::to_string(missingHeightLandUnresolved.load()) +
            ",\"policy\":\"worldspace-default-land-height\"");
    }
    for (std::size_t index = 0; index < inputs.size(); ++index) {
        if (const auto count = resolver.value.OutOfRangeReferences(index)) {
            Emit(
                "\"event\":\"out-of-range-master-references\",\"plugin\":" +
                JsonString(inputs[index].snapshot.Header().name) +
                ",\"references\":" + std::to_string(count) +
                ",\"policy\":\"resolved-to-source-plugin-inference\"");
        }
    }
    if (objectScene.world) {
        Emit(
            "\"event\":\"object-aware-summary\",\"checks\":" +
            std::to_string(objectChecks.load()) +
            ",\"rejections\":" + std::to_string(objectRejections.load()) +
            ",\"cliff_relocations\":" + std::to_string(objectCliffRelocations.load()));
        if (const char* path = std::getenv("OGC_IMPROVED_AUDIT")) {
            // Research: counts by cause, and per cause every object (base
            // form, model path) with its count, most first.
            const auto audit = ogc::NgioImprovedAuditTotal();
            std::ofstream out(path);
            out << "{\"counts\":{";
            bool first = true;
            for (const auto& [cause, n] : audit.counts) {
                out << (first ? "" : ",") << JsonString(cause) << ':' << n;
                first = false;
            }
            // Winding: each triangle mesh's signed volume (model frame).
            // Positive: triangles wound outward (counter-clockwise seen
            // from outside), so an upward ray that meets an up-facing
            // triangle is inside the solid.
            std::size_t positive = 0, negative = 0, flat = 0;
            for (std::size_t m = 0; m < objectScene.world->ModelCount(); ++m) {
                const auto& model = objectScene.world->Model(static_cast<std::uint32_t>(m));
                double volume = 0.0;
                std::size_t triangles = 0;
                for (const auto& piece : model.pieces) {
                    if (piece.pointCount != 3) continue;
                    const auto& a = model.points[piece.firstPoint];
                    const auto& b = model.points[piece.firstPoint + 1];
                    const auto& c = model.points[piece.firstPoint + 2];
                    volume += (static_cast<double>(a[0]) * (static_cast<double>(b[1]) * c[2] - static_cast<double>(b[2]) * c[1]) -
                        static_cast<double>(a[1]) * (static_cast<double>(b[0]) * c[2] - static_cast<double>(b[2]) * c[0]) +
                        static_cast<double>(a[2]) * (static_cast<double>(b[0]) * c[1] - static_cast<double>(b[1]) * c[0])) / 6.0;
                    ++triangles;
                }
                if (triangles < 4) continue;
                (volume > 1.0 ? positive : volume < -1.0 ? negative : flat) += 1;
            }
            out << "},\"mesh_winding\":{\"positive\":" << positive << ",\"negative\":" << negative
                << ",\"flat\":" << flat;
            out << "},\"box_instances\":" << objectScene.auditBoxKind.size() << ",\"objects\":{";
            first = true;
            for (const auto& [cause, map] : audit.objects) {
                std::vector<std::pair<std::uint64_t, std::string>> ranked;
                for (const auto& [object, n] : map) ranked.push_back({ n, object });
                std::sort(ranked.rbegin(), ranked.rend());
                out << (first ? "" : ",") << JsonString(cause) << ":[";
                first = false;
                for (std::size_t i = 0; i < ranked.size() && i < 200; ++i) {
                    const auto& object = ranked[i].second;
                    std::string model;
                    const auto colon = object.find(':');
                    if (colon != std::string::npos) {
                        const auto found = objectScene.baseModels.find({ object.substr(0, colon),
                            static_cast<std::uint32_t>(std::strtoul(object.substr(colon + 1, 6).c_str(), nullptr, 16)) });
                        if (found != objectScene.baseModels.end()) model = found->second.model;
                    }
                    out << (i ? "," : "") << "[" << ranked[i].first << ',' << JsonString(object) << ','
                        << JsonString(model) << ']';
                }
                out << "]";
            }
            out << "}}\n";
        }
    }
    if (rejectionReplay) {
        std::string samples;
        for (const auto& cell : rejectionReplay->IncompleteCells(40)) {
            if (!samples.empty()) {
                samples += ',';
            }
            char text[48];
            std::snprintf(
                text, sizeof(text), "[\"%08X\",%u,%u]",
                cell[0], cell[1], cell[2]);
            samples += text;
        }
        if (const char* statusPath = std::getenv("OGC_REPLAY_STATUS_FILE")) {
            std::ranges::sort(replayStatus);
            std::ofstream status(statusPath);
            for (const auto& line : replayStatus) {
                status << line << '\n';
            }
        }
        const auto summary = rejectionReplay->Summarize();
        Emit(
            "\"event\":\"rejection-replay-summary\",\"cells\":" +
            std::to_string(summary.cells) +
            ",\"rejections\":" + std::to_string(summary.rejections) +
            ",\"placed_cells\":" + std::to_string(summary.placedCells) +
            ",\"complete_cells\":" + std::to_string(summary.completeCells) +
            ",\"consumed_rejections\":" +
            std::to_string(summary.consumedRejections) +
            ",\"incomplete_samples\":[" + samples + "]");
    }
    phases.Mark("end");
    {
        std::string fields = "\"event\":\"phase-times\",\"phases\":[";
        bool first = true;
        for (const auto& [name, seconds] : phases.done) {
            fields += std::string(first ? "" : ",") + "{\"phase\":" + JsonString(name) +
                ",\"seconds\":" + JsonNumber(static_cast<float>(seconds));
            if (const auto detail = phases.details.find(name);
                detail != phases.details.end()) {
                fields += ",\"items\":" + std::to_string(detail->second.items);
                if (!detail->second.slowest.empty()) {
                    fields += ",\"slowest\":{\"item\":" + JsonString(detail->second.slowest) +
                        ",\"seconds\":" +
                        JsonNumber(static_cast<float>(detail->second.slowestSeconds)) + "}";
                }
                if (!detail->second.parts.empty()) {
                    fields += ",\"parts\":[";
                    for (std::size_t part = 0; part < detail->second.parts.size(); ++part) {
                        fields += std::string(part == 0 ? "" : ",") + "{\"name\":" +
                            JsonString(detail->second.parts[part].first) + ",\"seconds\":" +
                            JsonNumber(static_cast<float>(detail->second.parts[part].second)) + "}";
                    }
                    fields += "]";
                }
            }
            fields += "}";
            first = false;
        }
        fields += "],\"object_scene_build_seconds\":" +
            JsonNumber(static_cast<float>(objectSceneBuildSeconds.load())) +
            ",\"total_seconds\":" + JsonNumber(static_cast<float>(SecondsSince(started)));
        Emit(fields);
    }
    Emit(
        "\"event\":\"complete\",\"worldspaces_total\":" +
        std::to_string(worldspaces.size()) +
        ",\"cells_total\":" + std::to_string(jobs.size()) +
        ",\"landscapes_total\":" + std::to_string(landscapeCount) +
        ",\"grass_definitions\":" + std::to_string(grassDefinitions.size()) +
        ",\"worldspace_definitions\":" +
        std::to_string(worldspaceDefinitions.size()) +
        ",\"landscape_textures\":" + std::to_string(textureGrasses.size()) +
        ",\"unresolved_grass_links\":" +
        std::to_string(unresolvedGrassLinks) +
        ",\"missing_cell_coordinates\":" +
        std::to_string(missingCellCoordinates) +
        ",\"missing_context_references\":" +
        std::to_string(missingContextReferences) +
        ",\"placement_omitted_landscapes\":" +
        std::to_string(missingCellCoordinates + missingContextReferences) +
        ",\"unresolved_texture_layers\":" +
        std::to_string(unresolvedTextureLayersTotal) +
        ",\"unresolved_texture_cells\":" +
        std::to_string(unresolvedTextureCells) +
        ",\"invalid_cache_filenames\":" +
        std::to_string(invalidCacheFilenames) +
        ",\"overwritten_base_layers\":" +
        std::to_string(overwrittenBaseLayers) +
        ",\"overwritten_alpha_layers\":" +
        std::to_string(overwrittenAlphaLayers) +
        ",\"dropped_texture_layers\":" +
        std::to_string(overwrittenBaseLayers + overwrittenAlphaLayers) +
        ",\"inactive_alpha_anchor_links\":" +
        std::to_string(inactiveAlphaAnchorLinks) +
        ",\"selected_anchor_grass_links\":" +
        std::to_string(selectedAnchorGrassLinks) +
        ",\"per_texture_capped_anchor_links\":" +
        std::to_string(perTextureCappedAnchorLinks) +
        ",\"total_capped_anchor_links\":" +
        std::to_string(totalCappedAnchorLinks) +
        ",\"capped_grass_cells\":" + std::to_string(cappedGrassCells) +
        ",\"placement_ready_cells\":" +
        std::to_string(placementReadyCells) +
        ",\"placement_failed_cells\":" +
        std::to_string(placementFailedCells) +
        ",\"placement_candidates\":" +
        std::to_string(placementCandidates) +
        ",\"placement_scene_queries\":" +
        std::to_string(placementSceneQueries) +
        ",\"placement_scene_accepted_unchanged\":" +
        std::to_string(placementSceneAcceptedUnchanged) +
        ",\"placement_scene_rejected\":" +
        std::to_string(placementSceneRejected) +
        ",\"placement_scene_relocated\":" +
        std::to_string(placementSceneRelocated) +
        ",\"placement_scene_unsupported\":" +
        std::to_string(placementSceneUnsupported) +
        ",\"placement_scene_errors\":" +
        std::to_string(placementSceneErrors) +
        ",\"placement_instances\":" +
        std::to_string(placementInstances) +
        ",\"placement_payload_bytes\":" +
        std::to_string(placementPayloadBytes) +
        ",\"generation_failed_cells\":" +
        std::to_string(generationFailedCells) +
        ",\"generation_blocked_cells\":" +
        std::to_string(generationBlockedCells) +
        ",\"files_attempted\":" + std::to_string(
            outputRun ? outputRun->Progress().filesAttempted : 0u) +
        ",\"files_published\":" + std::to_string(
            outputRun ? outputRun->Progress().filesPublished : 0u) +
        ",\"files_failed\":" + std::to_string(
            outputRun ? outputRun->Progress().filesFailed : 0u) +
        ",\"files_reused\":" + std::to_string(
            outputRun ? outputRun->Progress().filesReused : 0u) +
        ",\"files_revalidation_failed\":" + std::to_string(
            outputRun ? outputRun->Progress().filesRevalidationFailed : 0u) +
        ",\"published_bytes\":" + std::to_string(
            outputRun ? outputRun->Progress().bytesPublished : 0u) +
        ",\"reused_bytes\":" + std::to_string(
            outputRun ? outputRun->Progress().bytesReused : 0u) +
        ",\"estimated_output_bytes\":" +
        (generateGrass && generationEstimateComplete ?
            std::to_string(generationEstimatedBytes) : "null") +
        ",\"estimate_status\":" +
        JsonString(generateGrass ?
            generationEstimateStatus :
            (collisionCgidAssemblyPreflight ?
                "collision-cgid-assembly-preflight-complete" :
                (collisionScenePreflight ?
                    "collision-scene-preflight-complete" :
                (compileBaseLand ? "waiting-for-mesh-assembly" :
                                   "waiting-for-placement-model")))) +
        ","
        "\"scheduling_policy\":\"deterministic-offline-worldspace-y-x\","
        "\"worldspace_scope\":\"all-winning-primary-land-jobs\","
        "\"ngio_worldspace_filter_status\":\"not-applied\","
        "\"ngio_direct_task_grid_status\":" +
        std::string(ngioTaskGrid ? "\"applied\"," : "\"not-applied\",") +
        "\"elapsed_seconds\":" + std::to_string(SecondsSince(started)));
    const int exitCode = (compileBaseLand &&
        (placementFailedCells != 0 || missingCellCoordinates != 0 ||
            missingContextReferences != 0)) ||
        (generateGrass && generationHasFailures) ||
        collisionCgidAssemblyOperationalFailure ?
        EXIT_FAILURE : EXIT_SUCCESS;
    // Every file is published and every event flushed. Skip tearing down the
    // tens of millions of small allocations: the OS reclaims them at once,
    // whereas freeing them one by one took minutes under Wine's heap.
    std::cout.flush();
    std::cerr.flush();
    std::fflush(nullptr);
    std::_Exit(exitCode);
}
