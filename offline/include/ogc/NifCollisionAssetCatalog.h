#pragma once

#include "ogc/AssetProvider.h"
#include "ogc/NifBlockDirectory.h"
#include "ogc/NifCollisionChain.h"
#include "ogc/NifSceneGraph.h"
#include "ogc/WinningRecordIndex.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    inline constexpr std::size_t
        kMaximumNifCollisionAssetCatalogPathElementsPerOwner = 4096u;
    inline constexpr std::size_t
        kMaximumNifCollisionAssetCatalogPathElementsTotal = 4u * 1024u * 1024u;

    struct NifCollisionAssetCatalogResult;

    struct NifCollisionAssetRequest
    {
        WinningRecordId base;
        std::string modelPath;
    };

    struct NifCollisionAssetBinding
    {
        WinningRecordId base;
        std::uint32_t assetIndex{};
    };

    enum class NifCollisionAssetStatus : std::uint8_t
    {
        decoded,
        sceneGraphIncomplete,
        assetNotFound,
        assetReadFailed,
        invalidNifDirectory,
        invalidSceneGraph,
    };

    // Exact decoded AV metadata retained for the explicitly project-
    // normalized owner-space diagnostic. This is not a native/world-space
    // transform claim.
    struct NifCollisionOwnerPathElement
    {
        std::uint32_t blockIndex{};
        std::uint32_t parentBlockIndex{ kNifNoReference };
        NifSceneTransform transform{};
    };

    enum class NifCollisionOwnerPathStatus : std::uint8_t
    {
        notAttempted,
        complete,
        unavailable,
        invalid,
        resourceLimit,
    };

    struct NifCollisionOwnerResult
    {
        std::uint32_t ownerBlockIndex{};
        NifCollisionChainStatus status{
            NifCollisionChainStatus::invalidDirectory };
        std::optional<NifSerializedCollisionChain> chain;
        std::string error;
        // Parallel direct-primitive diagnostic. It never changes the MOPP
        // status/chain above and is intentionally not consumed by the
        // triangle/CMSD authoring path.
        NifCollisionChainStatus primitiveStatus{
            NifCollisionChainStatus::invalidDirectory };
        std::optional<NifSerializedPrimitiveCollisionChain> primitiveChain;
        std::string primitiveError;
        NifCollisionOwnerPathStatus pathStatus{
            NifCollisionOwnerPathStatus::notAttempted };
        std::vector<NifCollisionOwnerPathElement> rootToOwnerPath;
        std::string pathError;
    };

    struct NifCollisionAssetEntry
    {
        std::string normalizedModelPath;
        NifCollisionAssetStatus status{ NifCollisionAssetStatus::assetNotFound };
        std::optional<AssetProvenance> provenance;
        std::size_t assetBytes{};
        std::string assetSha256;
        NifBlockDirectoryStatus directoryStatus{
            NifBlockDirectoryStatus::invalidHeader };
        NifSceneGraphStatus sceneGraphStatus{
            NifSceneGraphStatus::invalidDirectory };
        std::size_t rootCount{};
        std::size_t reachableAvObjectCount{};
        std::vector<NifCollisionOwnerResult> collisionOwners;
        std::string error;
    };

    struct NifCollisionAssetCatalogLimits
    {
        std::size_t maximumRequests{ 1024u * 1024u };
        std::size_t maximumAssets{ 1024u * 1024u };
        std::size_t maximumOwnersPerAsset{ 1024u * 1024u };
        std::size_t maximumPathElementsPerOwner{
            kMaximumNifCollisionAssetCatalogPathElementsPerOwner };
        std::size_t maximumPathElementsTotal{
            kMaximumNifCollisionAssetCatalogPathElementsTotal };
        std::size_t maximumModelPathBytes{ 4096u };
        std::size_t maximumOwnedBytes{ 256u * 1024u * 1024u };
    };

    struct NifCollisionAssetCatalogCounters
    {
        std::size_t requests{};
        std::size_t distinctAssets{};
        std::size_t assetsDecoded{};
        std::size_t assetsIncomplete{};
        std::size_t assetsNotFound{};
        std::size_t assetReadFailures{};
        std::size_t invalidDirectories{};
        std::size_t invalidSceneGraphs{};
        std::size_t reachableAvObjects{};
        std::size_t collisionOwners{};
        std::size_t serializedReadyOwners{};
        std::size_t primitiveShapeOwners{};
        std::size_t primitiveSerializedReadyOwners{};
        std::size_t primitiveBoxOwners{};
        std::size_t primitiveSphereOwners{};
        std::size_t primitiveCapsuleOwners{};
        std::size_t primitiveConvexVerticesOwners{};
        std::size_t primitiveUnsupportedShapeOwners{};
    };

    struct NifCollisionAssetCatalogStorage
    {
        // Retained vector/object and logical payload accounting charged to the
        // catalog's aggregate budget. Temporary provider bytes and parser
        // metadata are intentionally not retained by this boundary.
        std::size_t bindingBytes{};
        std::size_t assetEntryBytes{};
        std::size_t ownerEntryBytes{};
        std::size_t stringBytes{};
        std::size_t serializedChainLogicalBytes{};
        std::size_t primitiveChainLogicalBytes{};
        std::size_t primitiveShapeElementBytes{};
        std::size_t ownerPathElementBytes{};
        // Sum of all budget charges above, including fixed entry/object
        // storage and retained string/chain payloads. This is an estimate of
        // owned output bytes, not a host allocator census.
        std::size_t estimatedOwnedBytes{};
    };

    class NifCollisionAssetCatalog
    {
    public:
        [[nodiscard]] std::span<const NifCollisionAssetBinding> Bindings()
            const noexcept;
        [[nodiscard]] std::span<const NifCollisionAssetEntry> Assets()
            const noexcept;
        [[nodiscard]] const NifCollisionAssetEntry* Asset(
            std::size_t index) const noexcept;
        [[nodiscard]] const NifCollisionAssetCatalogCounters& Counters()
            const noexcept;
        [[nodiscard]] const NifCollisionAssetCatalogStorage& Storage()
            const noexcept;

    private:
        friend struct NifCollisionAssetCatalogResult;
        friend NifCollisionAssetCatalogResult BuildNifCollisionAssetCatalog(
            std::span<const NifCollisionAssetRequest>,
            std::span<const AssetSourcePtr>,
            const NifCollisionAssetCatalogLimits&);

        std::vector<NifCollisionAssetBinding> bindings_;
        std::vector<NifCollisionAssetEntry> assets_;
        NifCollisionAssetCatalogCounters counters_;
        NifCollisionAssetCatalogStorage storage_;
    };

    enum class NifCollisionAssetCatalogStatus : std::uint8_t
    {
        ready,
        invalidInput,
        invalidModelPath,
        resourceLimit,
        allocationFailure,
    };

    struct NifCollisionAssetCatalogResult
    {
        NifCollisionAssetCatalogStatus status{
            NifCollisionAssetCatalogStatus::invalidInput };
        NifCollisionAssetCatalog catalog;
        std::size_t requestIndex{};
        WinningRecordId base;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NifCollisionAssetCatalogStatus::ready;
        }
    };

    // Asset failures remain per-asset statuses so callers can diagnose a whole
    // load-order request set. An empty source list therefore reports requested
    // assets as not found; it is valid for an empty request set. Top-level
    // failure is reserved for invalid input, unsafe paths, or explicit catalog
    // resource-policy limits.
    [[nodiscard]] NifCollisionAssetCatalogResult BuildNifCollisionAssetCatalog(
        std::span<const NifCollisionAssetRequest> requests,
        std::span<const AssetSourcePtr> orderedSources,
        const NifCollisionAssetCatalogLimits& limits = {});
}
