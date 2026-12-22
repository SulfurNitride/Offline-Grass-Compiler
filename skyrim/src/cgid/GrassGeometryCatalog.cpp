#include "ogc/cgid/GrassGeometryCatalog.h"

#include "ogc/settings/GrassSettings.h"

#include <set>
#include <utility>

namespace ogc
{
    namespace
    {
        using Key = std::pair<std::string, std::uint32_t>;

        [[nodiscard]] GrassGeometryCatalogResult Failure(
            GrassGeometryCatalogStatus status,
            std::size_t requestIndex,
            const FormKey& grass,
            std::string error,
            NifGeometryStatus nifStatus = NifGeometryStatus::invalidHeader)
        {
            GrassGeometryCatalogResult result;
            result.status = status;
            result.requestIndex = requestIndex;
            result.grass = grass;
            result.error = std::move(error);
            result.nifStatus = nifStatus;
            return result;
        }

        [[nodiscard]] Key MakeKey(const FormKey& key)
        {
            return { key.plugin, key.localId };
        }
    }

    GrassGeometryCatalogResult ResolveGrassGeometryCatalog(
        std::span<const GrassGeometryRequest> requests,
        std::span<const AssetSourcePtr> orderedSources)
    {
        GrassGeometryCatalogResult result;
        result.status = GrassGeometryCatalogStatus::ready;
        result.entries.reserve(requests.size());
        std::set<Key> seen;
        for (std::size_t index = 0; index < requests.size(); ++index) {
            const auto& request = requests[index];
            if (request.grass.plugin.empty() || request.grass.localId == 0u ||
                !seen.insert(MakeKey(request.grass)).second) {
                return Failure(
                    GrassGeometryCatalogStatus::invalidInput,
                    index,
                    request.grass,
                    "grass geometry request has a null or duplicate FormKey");
            }

            const auto normalized = NormalizeGrassModelVirtualPath(
                request.modelPath);
            if (!normalized) {
                return Failure(
                    GrassGeometryCatalogStatus::invalidModelPath,
                    index,
                    request.grass,
                    normalized.error);
            }
            const auto asset = ResolveGrassModelAsset(
                normalized.path,
                orderedSources);
            if (asset.status == AssetReadStatus::notFound) {
                return Failure(
                    GrassGeometryCatalogStatus::assetNotFound,
                    index,
                    request.grass,
                    "winning grass model was not found in the ordered asset sources");
            }
            if (asset.status == AssetReadStatus::error) {
                return Failure(
                    GrassGeometryCatalogStatus::assetReadFailed,
                    index,
                    request.grass,
                    asset.error);
            }

            const auto geometry = DecodeSseGrassNifGeometry(asset.bytes);
            if (!geometry) {
                // Name the file and keep where it came from, so the caller
                // can point the user at the mod that supplies it.
                auto failure = Failure(
                    GrassGeometryCatalogStatus::unsupportedNif,
                    index,
                    request.grass,
                    normalized.path + " (" + std::to_string(asset.bytes.size()) +
                        " bytes): " + geometry.error,
                    geometry.status);
                failure.provenance = asset.provenance;
                return failure;
            }
            result.entries.push_back(ResolvedGrassGeometry{
                {
                    request.grass,
                    geometry.metadata.triangleCount,
                    geometry.metadata.vertexCount,
                },
                normalized.path,
                asset.provenance,
                asset.bytes.size(),
                ComputeSha256(asset.bytes),
                geometry.metadata.childBlockIndex,
                geometry.metadata.rootBlockType,
                geometry.metadata.blockType,
            });
        }
        return result;
    }
}
