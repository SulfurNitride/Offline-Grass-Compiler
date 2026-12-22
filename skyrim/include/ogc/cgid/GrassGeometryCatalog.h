#pragma once

#include "ogc/assets/AssetProvider.h"
#include "ogc/cgid/LogicalCgidAssembler.h"
#include "ogc/nif/NifGeometry.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    struct GrassGeometryRequest
    {
        FormKey grass;
        std::string modelPath;
    };

    struct ResolvedGrassGeometry
    {
        GrassGeometryMetadata assembly;
        std::string normalizedModelPath;
        AssetProvenance provenance;
        std::size_t assetBytes{};
        std::string assetSha256;
        std::uint32_t childBlockIndex{};
        std::string rootBlockType;
        std::string blockType;
    };

    enum class GrassGeometryCatalogStatus
    {
        ready,
        invalidInput,
        invalidModelPath,
        assetNotFound,
        assetReadFailed,
        unsupportedNif,
    };

    struct GrassGeometryCatalogResult
    {
        GrassGeometryCatalogStatus status{
            GrassGeometryCatalogStatus::invalidInput
        };
        std::vector<ResolvedGrassGeometry> entries;
        std::string error;
        std::size_t requestIndex{};
        FormKey grass;
        NifGeometryStatus nifStatus{ NifGeometryStatus::invalidHeader };
        // For an unreadable model: the asset source that supplied it.
        std::optional<AssetProvenance> provenance;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == GrassGeometryCatalogStatus::ready;
        }
    };

    // Resolves every requested winning GRAS model through caller-supplied
    // highest-to-lowest asset sources and extracts only Skyrim's exact root
    // child-zero geometry counts. Output preserves request order.
    [[nodiscard]] GrassGeometryCatalogResult ResolveGrassGeometryCatalog(
        std::span<const GrassGeometryRequest> requests,
        std::span<const AssetSourcePtr> orderedSources);
}
