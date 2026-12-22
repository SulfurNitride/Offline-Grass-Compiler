#pragma once

#include "ogc/cgid/Cgid.h"
#include "ogc/grass/CompactPlacement.h"
#include "ogc/grass/LandscapeGrass.h"
#include "ogc/grass/PackedInstance.h"
#include "ogc/records/LandscapeRecords.h"
#include "ogc/records/LoadOrder.h"
#include "ogc/records/WorldspaceRecords.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ogc
{
    inline constexpr std::uint8_t kNoSoulCairnInitialization =
        std::numeric_limits<std::uint8_t>::max();

    // Record types.
    inline constexpr std::uint32_t kCell = 0x4C4C4543u;
    inline constexpr std::uint32_t kGrass = 0x53415247u;
    inline constexpr std::uint32_t kLandscape = 0x444E414Cu;
    inline constexpr std::uint32_t kLandscapeTexture = 0x5845544Cu;
    inline constexpr std::uint32_t kWorldspace = 0x444C5257u;

    // A FormKey as a map key: plugin name, local id.
    using Key = std::pair<std::string, std::uint32_t>;

    [[nodiscard]] inline Key MakeKey(const FormKey& key)
    {
        return { key.plugin, key.localId };
    }

    struct PlacementTypeSummary
    {
        FormKey key;
        std::uint32_t runtimeFormId{};
        std::array<std::uint64_t, kLandscapeQuadrantCount>
            quadrantInstances{};
        std::uint64_t packedDigest{ kPackedWordsFnv1a64Offset };
    };

    // One cell to generate: what the load order says about it, then what each
    // stage found or made.
    struct CellJob
    {
        FormKey worldspace;
        FormKey cell;
        FormKey landscape;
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
        // The centre of the loaded square during the first generation.
        std::optional<std::array<std::int32_t, 2>> ngioLoadCenter;
        std::string worldspaceEditorId;
        std::optional<std::uint8_t> rawWorldspaceFlags;
        std::optional<std::uint16_t> cellFlags;
        std::optional<float> cellWaterLevel;
        std::optional<float> worldspaceDefaultWaterHeight;
        std::optional<std::uint32_t> rawWorldspaceParentFormId;
        std::optional<std::uint16_t> rawWorldspaceParentFlags;
        std::optional<FormKey> resolvedWorldspaceParent;
        WaterResolution waterResolution;
        std::optional<FormKey> waterSourceWorldspace;
        std::size_t layerCount{};
        bool hasHeights{};
        bool hasNormals{};
        bool hasColors{};
        std::size_t grassTextureLayers{};
        std::size_t grassTypes{};
        std::size_t grassLinks{};
        std::size_t unresolvedTextureLayers{};
        std::vector<FormKey> unresolvedTextureKeys;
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
        FormKey placementFailedGrass;  // the grass placement stopped at, if any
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
        // Held compactly between the passes (CompactPlacement.h).
        std::shared_ptr<const CompactPlacement> placementResult;
        // The assembled file, kept for publication.
        std::shared_ptr<const CgidFile> assembledFile;
        EffectiveLandscapeGrassLinks effectiveGrassLinks;
        std::string assemblyStatus{ "not-requested" };
        std::string assemblyError;
        std::size_t assemblyTypes{};
        std::size_t assemblyDuplicateTypes{};
        std::size_t assemblySkippedAppendBatches{};
        std::uint64_t assemblySkippedAppendInstances{};
        std::size_t assemblyPatches{};
        std::uint64_t assemblyInstances{};
        std::size_t assemblyBytes{};
        std::string assemblySha256;
        std::string publicationStatus{ "not-requested" };
        std::string publicationError;
        std::string publishedPath;
    };

    struct WorldspaceDefinition
    {
        WorldspaceRecord record;
        std::optional<FormKey> resolvedParent;
        SoulCairnSourceProvenance source;
    };

    struct CellDefinition
    {
        CellRecord record;
        SoulCairnSourceProvenance source;
    };

    // "Tamriel (4,-12)", for the log.
    [[nodiscard]] inline std::string CellText(const CellJob& job)
    {
        return job.worldspaceEditorId + " (" + std::to_string(job.coordinates[0]) +
            ',' + std::to_string(job.coordinates[1]) + ')';
    }
}
