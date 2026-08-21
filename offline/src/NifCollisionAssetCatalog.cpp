#include "ogc/NifCollisionAssetCatalog.h"

#include "ogc/GrassSettings.h"

#include <limits>
#include <map>
#include <new>
#include <set>
#include <string_view>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace ogc
{
    namespace
    {
        [[nodiscard]] bool AddChecked(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (right > (std::numeric_limits<std::size_t>::max)() - left) {
                return false;
            }
            result = left + right;
            return true;
        }

        [[nodiscard]] bool MultiplyChecked(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (left != 0u &&
                right > (std::numeric_limits<std::size_t>::max)() / left) {
                return false;
            }
            result = left * right;
            return true;
        }

        class Budget
        {
        public:
            explicit Budget(std::size_t maximum) : maximum_(maximum) {}

            [[nodiscard]] bool Consume(std::size_t bytes) noexcept
            {
                std::size_t next{};
                if (!AddChecked(used_, bytes, next) || next > maximum_) {
                    return false;
                }
                used_ = next;
                return true;
            }

            [[nodiscard]] std::size_t Used() const noexcept
            {
                return used_;
            }

        private:
            std::size_t maximum_{};
            std::size_t used_{};
        };

        template <class T>
        [[nodiscard]] bool AddVectorBytes(
            std::size_t count,
            std::size_t& total) noexcept
        {
            std::size_t bytes{};
            std::size_t next{};
            return MultiplyChecked(count, sizeof(T), bytes) &&
                AddChecked(total, bytes, next) && (total = next, true);
        }

        [[nodiscard]] bool MeasureChain(
            const NifSerializedCollisionChain& chain,
            std::size_t& bytes) noexcept
        {
            bytes = sizeof(NifSerializedCollisionChain);
            std::size_t next{};
            if (!AddChecked(bytes, chain.rigidBody.type.size(), next)) return false;
            bytes = next;
            if (!AddVectorBytes<std::uint32_t>(
                    chain.rigidBody.constraintChildReferences.size(), bytes) ||
                !AddVectorBytes<std::byte>(chain.mopp.opaqueData.size(), bytes) ||
                !AddVectorBytes<std::uint32_t>(
                    chain.compressedMeshData.materials32.size(), bytes) ||
                !AddVectorBytes<std::uint32_t>(
                    chain.compressedMeshData.materials16.size(), bytes) ||
                !AddVectorBytes<std::uint32_t>(
                    chain.compressedMeshData.materials8.size(), bytes) ||
                !AddVectorBytes<NifCompressedMeshMaterial>(
                    chain.compressedMeshData.materials.size(), bytes) ||
                !AddVectorBytes<NifCompressedMeshTransform>(
                    chain.compressedMeshData.transforms.size(), bytes) ||
                !AddVectorBytes<NifCollisionVector4>(
                    chain.compressedMeshData.bigVertices.size(), bytes) ||
                !AddVectorBytes<NifCompressedMeshBigTriangle>(
                    chain.compressedMeshData.bigTriangles.size(), bytes) ||
                !AddVectorBytes<NifCompressedMeshChunk>(
                    chain.compressedMeshData.chunks.size(), bytes)) {
                return false;
            }
            for (const auto& chunk : chain.compressedMeshData.chunks) {
                if (!AddVectorBytes<std::uint16_t>(chunk.vertices.size(), bytes) ||
                    !AddVectorBytes<std::uint16_t>(chunk.indices.size(), bytes) ||
                    !AddVectorBytes<std::uint16_t>(chunk.strips.size(), bytes) ||
                    !AddVectorBytes<std::uint16_t>(
                        chunk.weldingInformation.size(), bytes)) {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] bool MeasurePrimitiveChain(
            const NifSerializedPrimitiveCollisionChain& chain,
            std::size_t& logicalBytes,
            std::size_t& elementCapacityBytes) noexcept
        {
            logicalBytes = sizeof(NifSerializedPrimitiveCollisionChain);
            elementCapacityBytes = 0u;
            std::size_t next{};
            if (!AddChecked(logicalBytes, chain.rigidBody.type.size(), next))
                return false;
            logicalBytes = next;
            if (!AddVectorBytes<std::uint32_t>(
                    chain.rigidBody.constraintChildReferences.size(),
                    logicalBytes)) {
                return false;
            }
            const auto addElements = [&elementCapacityBytes](
                                         std::size_t count,
                                         std::size_t elementSize) noexcept {
                std::size_t bytes{};
                std::size_t nextBytes{};
                return MultiplyChecked(count, elementSize, bytes) &&
                    AddChecked(elementCapacityBytes, bytes, nextBytes) &&
                    (elementCapacityBytes = nextBytes, true);
            };
            const auto addVector = [&addElements](const auto& values) noexcept {
                using Value = typename std::decay_t<decltype(values)>::value_type;
                return addElements(values.capacity(), sizeof(Value));
            };
            return std::visit(
                [&addVector](const auto& shape) noexcept {
                    if constexpr (requires { shape.verts; shape.normals; }) {
                        return addVector(shape.verts) && addVector(shape.normals);
                    } else {
                        return true;
                    }
                },
                chain.shape);
        }

        [[nodiscard]] NifCollisionAssetCatalogResult Failure(
            NifCollisionAssetCatalogStatus status,
            std::size_t requestIndex,
            WinningRecordId base,
            std::string error)
        {
            NifCollisionAssetCatalogResult result;
            result.status = status;
            result.requestIndex = requestIndex;
            result.base = base;
            result.error = std::move(error);
            return result;
        }

        [[nodiscard]] bool ConsumeString(
            Budget& budget,
            NifCollisionAssetCatalogStorage& storage,
            std::string_view value) noexcept
        {
            if (!budget.Consume(value.size())) return false;
            std::size_t next{};
            if (!AddChecked(storage.stringBytes, value.size(), next)) return false;
            storage.stringBytes = next;
            return true;
        }

        [[nodiscard]] bool ConsumeOwnedString(
            Budget& budget,
            NifCollisionAssetCatalogStorage& storage,
            const std::string& value) noexcept
        {
            if (!budget.Consume(value.capacity())) return false;
            std::size_t next{};
            if (!AddChecked(storage.stringBytes, value.capacity(), next))
                return false;
            storage.stringBytes = next;
            return true;
        }

        [[nodiscard]] bool AddStorageBytes(
            std::size_t& storage,
            std::size_t bytes) noexcept
        {
            std::size_t next{};
            if (!AddChecked(storage, bytes, next)) return false;
            storage = next;
            return true;
        }

        struct AssetBuildContext
        {
            std::size_t firstRequestIndex{};
            WinningRecordId firstBase;
        };

        [[nodiscard]] NifCollisionOwnerPathStatus CountOwnerPath(
            const NifSceneGraph& graph,
            std::uint32_t ownerBlockIndex,
            std::size_t maximumPathElementsPerOwner,
            std::size_t& count) noexcept
        {
            count = 0u;
            const auto blocks = graph.Blocks();
            const auto parents = graph.ParentIndices();
            if (parents.size() != blocks.size() ||
                ownerBlockIndex >= blocks.size()) {
                return NifCollisionOwnerPathStatus::invalid;
            }
            std::uint32_t current = ownerBlockIndex;
            for (std::size_t steps = 0u; steps <= blocks.size(); ++steps) {
                if (current >= blocks.size() ||
                    blocks[current].index != current ||
                    !blocks[current].avObject) {
                    return NifCollisionOwnerPathStatus::invalid;
                }
                if (count == maximumPathElementsPerOwner) {
                    return NifCollisionOwnerPathStatus::resourceLimit;
                }
                ++count;
                const auto parent = parents[current];
                if (parent == kNifNoReference) {
                    return count == 0u ?
                        NifCollisionOwnerPathStatus::invalid :
                        NifCollisionOwnerPathStatus::complete;
                }
                current = parent;
            }
            return NifCollisionOwnerPathStatus::invalid;
        }

        [[nodiscard]] const char* OwnerPathError(
            NifCollisionOwnerPathStatus status) noexcept
        {
            switch (status) {
            case NifCollisionOwnerPathStatus::invalid:
                return "root-to-owner path is incomplete or malformed";
            case NifCollisionOwnerPathStatus::resourceLimit:
                return "root-to-owner path exceeds the configured limit";
            default:
                return "root-to-owner path is unavailable";
            }
        }
    }

    std::span<const NifCollisionAssetBinding>
        NifCollisionAssetCatalog::Bindings() const noexcept
    {
        return bindings_;
    }

    std::span<const NifCollisionAssetEntry>
        NifCollisionAssetCatalog::Assets() const noexcept
    {
        return assets_;
    }

    const NifCollisionAssetEntry* NifCollisionAssetCatalog::Asset(
        std::size_t index) const noexcept
    {
        return index < assets_.size() ? &assets_[index] : nullptr;
    }

    const NifCollisionAssetCatalogCounters&
        NifCollisionAssetCatalog::Counters() const noexcept
    {
        return counters_;
    }

    const NifCollisionAssetCatalogStorage&
        NifCollisionAssetCatalog::Storage() const noexcept
    {
        return storage_;
    }

    NifCollisionAssetCatalogResult BuildNifCollisionAssetCatalog(
        std::span<const NifCollisionAssetRequest> requests,
        std::span<const AssetSourcePtr> orderedSources,
        const NifCollisionAssetCatalogLimits& limits)
    {
        try {
        if (requests.size() > limits.maximumRequests ||
            limits.maximumAssets == 0u || limits.maximumOwnersPerAsset == 0u ||
            limits.maximumPathElementsPerOwner == 0u ||
            limits.maximumPathElementsTotal == 0u ||
            limits.maximumPathElementsPerOwner >
                kMaximumNifCollisionAssetCatalogPathElementsPerOwner ||
            limits.maximumPathElementsTotal >
                kMaximumNifCollisionAssetCatalogPathElementsTotal ||
            limits.maximumModelPathBytes == 0u ||
            limits.maximumOwnedBytes == 0u) {
            return Failure(
                NifCollisionAssetCatalogStatus::resourceLimit,
                0u,
                {},
                "collision asset catalog input exceeds or disables a resource limit");
        }
        for (const auto& source : orderedSources) {
            if (!source) {
                return Failure(
                    NifCollisionAssetCatalogStatus::invalidInput,
                    0u,
                    {},
                    "collision asset catalog contains a null asset source");
            }
        }

        NifCollisionAssetCatalog catalog;
        catalog.counters_.requests = requests.size();
        Budget budget(limits.maximumOwnedBytes);
        std::size_t bindingBytes{};
        if (!MultiplyChecked(
                requests.size(), sizeof(NifCollisionAssetBinding), bindingBytes) ||
            !budget.Consume(bindingBytes)) {
            return Failure(
                NifCollisionAssetCatalogStatus::resourceLimit,
                0u,
                {},
                "collision asset bindings exceed the aggregate owned-byte limit");
        }
        catalog.bindings_.reserve(requests.size());
        std::size_t bindingCapacityBytes{};
        if (!MultiplyChecked(
                catalog.bindings_.capacity(),
                sizeof(NifCollisionAssetBinding),
                bindingCapacityBytes) ||
            bindingCapacityBytes < bindingBytes ||
            !budget.Consume(bindingCapacityBytes - bindingBytes)) {
            return Failure(
                NifCollisionAssetCatalogStatus::resourceLimit,
                0u,
                {},
                "collision asset binding capacity exceeds the aggregate owned-byte limit");
        }
        catalog.storage_.bindingBytes = bindingCapacityBytes;

        std::set<std::uint32_t> seenBases;
        std::map<std::string, std::uint32_t> assetByPath;
        std::vector<std::string_view> uniquePaths;
        std::vector<AssetBuildContext> contexts;
        for (std::size_t index = 0; index < requests.size(); ++index) {
            const auto& request = requests[index];
            if (!seenBases.insert(request.base.value).second) {
                return Failure(
                    NifCollisionAssetCatalogStatus::invalidInput,
                    index,
                    request.base,
                    "collision asset request repeats a winning base ID");
            }
            if (request.modelPath.size() > limits.maximumModelPathBytes) {
                return Failure(
                    NifCollisionAssetCatalogStatus::resourceLimit,
                    index,
                    request.base,
                    "collision asset model path exceeds the path-byte limit");
            }
            const auto normalized = NormalizeGrassModelVirtualPath(
                request.modelPath);
            if (!normalized) {
                return Failure(
                    NifCollisionAssetCatalogStatus::invalidModelPath,
                    index,
                    request.base,
                    normalized.error);
            }
            if (normalized.path.size() > limits.maximumModelPathBytes) {
                return Failure(
                    NifCollisionAssetCatalogStatus::resourceLimit,
                    index,
                    request.base,
                    "canonical collision asset model path exceeds the path-byte limit");
            }
            auto found = assetByPath.find(normalized.path);
            std::uint32_t assetIndex{};
            if (found == assetByPath.end()) {
                if (uniquePaths.size() >= limits.maximumAssets ||
                    uniquePaths.size() >=
                        (std::numeric_limits<std::uint32_t>::max)()) {
                    return Failure(
                        NifCollisionAssetCatalogStatus::resourceLimit,
                        index,
                        request.base,
                        "collision asset catalog exceeds the distinct-asset limit");
                }
                assetIndex = static_cast<std::uint32_t>(uniquePaths.size());
                const auto [inserted, insertedNew] = assetByPath.emplace(
                    normalized.path,
                    assetIndex);
                if (!insertedNew) {
                    return Failure(
                        NifCollisionAssetCatalogStatus::invalidInput,
                        index,
                        request.base,
                        "collision asset path index changed during canonicalization");
                }
                uniquePaths.push_back(inserted->first);
                contexts.push_back({ index, request.base });
            } else {
                assetIndex = found->second;
            }
        }

        std::size_t assetBytes{};
        if (!MultiplyChecked(
                uniquePaths.size(), sizeof(NifCollisionAssetEntry), assetBytes) ||
            !budget.Consume(assetBytes)) {
            return Failure(
                NifCollisionAssetCatalogStatus::resourceLimit,
                0u,
                {},
                "collision asset entries exceed the aggregate owned-byte limit");
        }
        catalog.assets_.reserve(uniquePaths.size());
        std::size_t assetCapacityBytes{};
        if (!MultiplyChecked(
                catalog.assets_.capacity(),
                sizeof(NifCollisionAssetEntry),
                assetCapacityBytes) ||
            assetCapacityBytes < assetBytes ||
            !budget.Consume(assetCapacityBytes - assetBytes)) {
            return Failure(
                NifCollisionAssetCatalogStatus::resourceLimit,
                0u,
                {},
                "collision asset capacity exceeds the aggregate owned-byte limit");
        }
        catalog.storage_.assetEntryBytes = assetCapacityBytes;
        for (std::size_t index = 0; index < uniquePaths.size(); ++index) {
            if (!ConsumeString(
                    budget,
                    catalog.storage_,
                    uniquePaths[index])) {
                return Failure(
                    NifCollisionAssetCatalogStatus::resourceLimit,
                    contexts[index].firstRequestIndex,
                    contexts[index].firstBase,
                    "collision asset path exceeds the aggregate owned-byte limit");
            }
            NifCollisionAssetEntry entry;
            entry.normalizedModelPath = std::string(uniquePaths[index]);
            catalog.assets_.push_back(std::move(entry));
        }
        catalog.counters_.distinctAssets = uniquePaths.size();

        for (std::size_t index = 0; index < requests.size(); ++index) {
            const auto normalized = NormalizeGrassModelVirtualPath(
                requests[index].modelPath);
            const auto found = assetByPath.find(normalized.path);
            catalog.bindings_.push_back({
                requests[index].base,
                found->second,
            });
        }

        // Catalog-wide path element preflight; retained capacities are
        // charged separately after each owner vector reserve.
        std::size_t pathElementTotal = 0u;
        for (std::size_t assetIndex = 0; assetIndex < catalog.assets_.size();
             ++assetIndex) {
            auto& entry = catalog.assets_[assetIndex];
            const auto& context = contexts[assetIndex];
            auto asset = ResolveGrassModelAsset(
                entry.normalizedModelPath,
                orderedSources);
            if (asset.status == AssetReadStatus::notFound) {
                entry.status = NifCollisionAssetStatus::assetNotFound;
                entry.error = "collision model was not found in ordered sources";
                if (!ConsumeString(budget, catalog.storage_, entry.error)) {
                    return Failure(
                        NifCollisionAssetCatalogStatus::resourceLimit,
                        context.firstRequestIndex,
                        context.firstBase,
                        "collision asset error text exceeds the owned-byte limit");
                }
                ++catalog.counters_.assetsNotFound;
                continue;
            }
            if (asset.status == AssetReadStatus::error) {
                entry.status = NifCollisionAssetStatus::assetReadFailed;
                entry.error = std::move(asset.error);
                if (!ConsumeString(budget, catalog.storage_, entry.error)) {
                    return Failure(
                        NifCollisionAssetCatalogStatus::resourceLimit,
                        context.firstRequestIndex,
                        context.firstBase,
                        "collision asset error text exceeds the owned-byte limit");
                }
                ++catalog.counters_.assetReadFailures;
                continue;
            }
            entry.provenance = std::move(asset.provenance);
            entry.assetBytes = asset.bytes.size();
            entry.assetSha256 = ComputeSha256(asset.bytes);
            if (!ConsumeString(
                    budget, catalog.storage_, entry.assetSha256) ||
                !ConsumeString(
                    budget, catalog.storage_, entry.provenance->sourceName) ||
                !ConsumeString(
                    budget, catalog.storage_, entry.provenance->location)) {
                return Failure(
                    NifCollisionAssetCatalogStatus::resourceLimit,
                    context.firstRequestIndex,
                    context.firstBase,
                    "collision asset provenance exceeds the owned-byte limit");
            }

            const auto directory = DecodeSseNifBlockDirectory(asset.bytes);
            entry.directoryStatus = directory.status;
            if (!directory) {
                entry.status = NifCollisionAssetStatus::invalidNifDirectory;
                entry.error = directory.error;
                if (!ConsumeString(budget, catalog.storage_, entry.error)) {
                    return Failure(
                        NifCollisionAssetCatalogStatus::resourceLimit,
                        context.firstRequestIndex,
                        context.firstBase,
                        "collision directory error exceeds the owned-byte limit");
                }
                ++catalog.counters_.invalidDirectories;
                continue;
            }
            entry.rootCount = directory.directory.RootIndices().size();
            const auto graph = DecodeNifSceneGraph(directory.directory);
            entry.sceneGraphStatus = graph.status;
            if (graph.status != NifSceneGraphStatus::ready &&
                graph.status !=
                    NifSceneGraphStatus::incompleteUnsupportedTraversal) {
                entry.status = NifCollisionAssetStatus::invalidSceneGraph;
                entry.error = graph.error;
                if (!ConsumeString(budget, catalog.storage_, entry.error)) {
                    return Failure(
                        NifCollisionAssetCatalogStatus::resourceLimit,
                        context.firstRequestIndex,
                        context.firstBase,
                        "collision graph error exceeds the owned-byte limit");
                }
                ++catalog.counters_.invalidSceneGraphs;
                continue;
            }
            entry.status = graph.status == NifSceneGraphStatus::ready ?
                NifCollisionAssetStatus::decoded :
                NifCollisionAssetStatus::sceneGraphIncomplete;
            if (entry.status == NifCollisionAssetStatus::decoded)
                ++catalog.counters_.assetsDecoded;
            else
                ++catalog.counters_.assetsIncomplete;

            std::size_t ownerCount{};
            for (const auto& block : graph.graph.Blocks()) {
                if (graph.graph.ReachableFromRoots()[block.index] != 0u &&
                    block.avObject &&
                    block.avObject->collisionReference != kNifNoReference) {
                    ++ownerCount;
                }
            }
            if (ownerCount > limits.maximumOwnersPerAsset) {
                return Failure(
                    NifCollisionAssetCatalogStatus::resourceLimit,
                    context.firstRequestIndex,
                    context.firstBase,
                    "collision owner count exceeds the per-asset limit");
            }
            for (const auto& block : graph.graph.Blocks()) {
                if (graph.graph.ReachableFromRoots()[block.index] == 0u ||
                    !block.avObject ||
                    block.avObject->collisionReference == kNifNoReference) {
                    continue;
                }
                std::size_t pathCount{};
                const auto pathStatus = CountOwnerPath(
                    graph.graph,
                    block.index,
                    limits.maximumPathElementsPerOwner,
                    pathCount);
                if (pathStatus == NifCollisionOwnerPathStatus::resourceLimit) {
                    return Failure(
                        NifCollisionAssetCatalogStatus::resourceLimit,
                        context.firstRequestIndex,
                        context.firstBase,
                        "collision owner path exceeds the per-owner limit");
                }
                if (pathStatus == NifCollisionOwnerPathStatus::complete) {
                    std::size_t nextPathTotal{};
                    if (!AddChecked(
                            pathElementTotal, pathCount, nextPathTotal) ||
                        nextPathTotal > limits.maximumPathElementsTotal) {
                        return Failure(
                            NifCollisionAssetCatalogStatus::resourceLimit,
                            context.firstRequestIndex,
                            context.firstBase,
                            "collision owner paths exceed the aggregate element limit");
                    }
                    pathElementTotal = nextPathTotal;
                }
            }
            std::size_t ownerBytes{};
            if (!MultiplyChecked(
                    ownerCount, sizeof(NifCollisionOwnerResult), ownerBytes) ||
                !budget.Consume(ownerBytes)) {
                return Failure(
                    NifCollisionAssetCatalogStatus::resourceLimit,
                    context.firstRequestIndex,
                    context.firstBase,
                    "collision owner metadata exceeds the aggregate owned-byte limit");
            }
            entry.collisionOwners.reserve(ownerCount);
            std::size_t ownerCapacityBytes{};
            if (!MultiplyChecked(
                    entry.collisionOwners.capacity(),
                    sizeof(NifCollisionOwnerResult),
                    ownerCapacityBytes) ||
                ownerCapacityBytes < ownerBytes ||
                !budget.Consume(ownerCapacityBytes - ownerBytes) ||
                !AddStorageBytes(
                    catalog.storage_.ownerEntryBytes,
                    ownerCapacityBytes)) {
                return Failure(
                    NifCollisionAssetCatalogStatus::resourceLimit,
                    context.firstRequestIndex,
                    context.firstBase,
                    "collision owner capacity exceeds the aggregate owned-byte limit");
            }

            for (const auto& block : graph.graph.Blocks()) {
                if (graph.graph.ReachableFromRoots()[block.index] == 0u ||
                    !block.avObject) {
                    continue;
                }
                ++entry.reachableAvObjectCount;
                ++catalog.counters_.reachableAvObjects;
                if (block.avObject->collisionReference == kNifNoReference) {
                    continue;
                }
                auto decoded = DecodeSseSerializedCollisionChain(
                    directory.directory,
                    block.index);
                auto primitiveDecoded =
                    DecodeSseSerializedPrimitiveCollisionChain(
                        directory.directory,
                        block.index);
                std::size_t chainBytes{};
                if (decoded.chain &&
                    (!MeasureChain(*decoded.chain, chainBytes) ||
                     !budget.Consume(chainBytes))) {
                    return Failure(
                        NifCollisionAssetCatalogStatus::resourceLimit,
                        context.firstRequestIndex,
                        context.firstBase,
                        "decoded collision chains exceed the aggregate owned-byte limit");
                }
                std::size_t primitiveChainBytes{};
                std::size_t primitiveElementCapacityBytes{};
                if (primitiveDecoded.chain &&
                    (!MeasurePrimitiveChain(
                         *primitiveDecoded.chain,
                         primitiveChainBytes,
                         primitiveElementCapacityBytes) ||
                     !budget.Consume(primitiveChainBytes) ||
                     !budget.Consume(primitiveElementCapacityBytes))) {
                    return Failure(
                        NifCollisionAssetCatalogStatus::resourceLimit,
                        context.firstRequestIndex,
                        context.firstBase,
                        "decoded primitive collision chains exceed the aggregate owned-byte limit");
                }
                if (!ConsumeString(budget, catalog.storage_, decoded.error)) {
                    return Failure(
                        NifCollisionAssetCatalogStatus::resourceLimit,
                        context.firstRequestIndex,
                        context.firstBase,
                        "collision owner metadata exceeds the aggregate owned-byte limit");
                }
                if (!ConsumeString(
                        budget, catalog.storage_, primitiveDecoded.error)) {
                    return Failure(
                        NifCollisionAssetCatalogStatus::resourceLimit,
                        context.firstRequestIndex,
                        context.firstBase,
                        "primitive collision owner metadata exceeds the aggregate owned-byte limit");
                }
                NifCollisionOwnerResult ownerResult;
                ownerResult.ownerBlockIndex = block.index;
                ownerResult.status = decoded.status;
                ownerResult.chain = std::move(decoded.chain);
                ownerResult.error = std::move(decoded.error);
                ownerResult.primitiveStatus = primitiveDecoded.status;
                ownerResult.primitiveChain = std::move(primitiveDecoded.chain);
                ownerResult.primitiveError = std::move(primitiveDecoded.error);
                std::size_t pathCount{};
                ownerResult.pathStatus = CountOwnerPath(
                    graph.graph,
                    block.index,
                    limits.maximumPathElementsPerOwner,
                    pathCount);
                if (ownerResult.pathStatus ==
                    NifCollisionOwnerPathStatus::complete) {
                    std::size_t requestedPathBytes{};
                    if (!MultiplyChecked(
                            pathCount,
                            sizeof(NifCollisionOwnerPathElement),
                            requestedPathBytes) ||
                        !budget.Consume(requestedPathBytes)) {
                        return Failure(
                            NifCollisionAssetCatalogStatus::resourceLimit,
                            context.firstRequestIndex,
                            context.firstBase,
                            "collision owner path storage exceeds the owned-byte limit");
                    }
                    ownerResult.rootToOwnerPath.resize(pathCount);
                    std::uint32_t current = block.index;
                    for (std::size_t reverse = pathCount; reverse != 0u;
                         --reverse) {
                        const auto* pathBlock = graph.graph.Block(current);
                        if (pathBlock == nullptr || !pathBlock->avObject) {
                            std::vector<NifCollisionOwnerPathElement>{}.swap(
                                ownerResult.rootToOwnerPath);
                            ownerResult.pathStatus =
                                NifCollisionOwnerPathStatus::invalid;
                            break;
                        }
                        auto& element = ownerResult.rootToOwnerPath[reverse - 1u];
                        element.blockIndex = current;
                        element.parentBlockIndex =
                            graph.graph.ParentIndices()[current];
                        element.transform = pathBlock->avObject->transform;
                        const auto parent =
                            graph.graph.ParentIndices()[current];
                        if (reverse > 1u) {
                            if (parent == kNifNoReference) {
                                std::vector<NifCollisionOwnerPathElement>{}.swap(
                                    ownerResult.rootToOwnerPath);
                                ownerResult.pathStatus =
                                    NifCollisionOwnerPathStatus::invalid;
                                break;
                            }
                            current = parent;
                        } else if (parent != kNifNoReference) {
                            std::vector<NifCollisionOwnerPathElement>{}.swap(
                                ownerResult.rootToOwnerPath);
                            ownerResult.pathStatus =
                                NifCollisionOwnerPathStatus::invalid;
                            break;
                        }
                    }
                }
                if (ownerResult.pathStatus !=
                    NifCollisionOwnerPathStatus::complete) {
                    ownerResult.pathError =
                        OwnerPathError(ownerResult.pathStatus);
                    if (!ConsumeOwnedString(
                            budget, catalog.storage_, ownerResult.pathError)) {
                        return Failure(
                            NifCollisionAssetCatalogStatus::resourceLimit,
                            context.firstRequestIndex,
                            context.firstBase,
                            "collision owner path error exceeds the owned-byte limit");
                    }
                }
                if (ownerResult.pathStatus ==
                    NifCollisionOwnerPathStatus::complete) {
                    std::size_t actualPathBytes{};
                    std::size_t requestedPathBytes{};
                    if (!MultiplyChecked(
                            ownerResult.rootToOwnerPath.capacity(),
                            sizeof(NifCollisionOwnerPathElement),
                            actualPathBytes) ||
                        !MultiplyChecked(
                            pathCount,
                            sizeof(NifCollisionOwnerPathElement),
                            requestedPathBytes) ||
                        actualPathBytes < requestedPathBytes ||
                        !budget.Consume(actualPathBytes - requestedPathBytes) ||
                        !AddStorageBytes(
                            catalog.storage_.ownerPathElementBytes,
                            actualPathBytes)) {
                        return Failure(
                            NifCollisionAssetCatalogStatus::resourceLimit,
                            context.firstRequestIndex,
                            context.firstBase,
                            "collision owner path capacity exceeds the owned-byte limit");
                    }
                }
                entry.collisionOwners.push_back(std::move(ownerResult));
                if (!AddStorageBytes(
                        catalog.storage_.serializedChainLogicalBytes,
                        chainBytes)) {
                    return Failure(
                        NifCollisionAssetCatalogStatus::resourceLimit,
                        context.firstRequestIndex,
                        context.firstBase,
                        "collision owner storage overflows the accounting range");
                }
                if (!AddStorageBytes(
                        catalog.storage_.primitiveChainLogicalBytes,
                        primitiveChainBytes) ||
                    !AddStorageBytes(
                        catalog.storage_.primitiveShapeElementBytes,
                        primitiveElementCapacityBytes)) {
                    return Failure(
                        NifCollisionAssetCatalogStatus::resourceLimit,
                        context.firstRequestIndex,
                        context.firstBase,
                        "primitive collision owner storage overflows the accounting range");
                }
                ++catalog.counters_.collisionOwners;
                if (entry.collisionOwners.back().status ==
                    NifCollisionChainStatus::serializedReady) {
                    ++catalog.counters_.serializedReadyOwners;
                }
                const auto& retainedOwner = entry.collisionOwners.back();
                if (retainedOwner.primitiveChain) {
                    ++catalog.counters_.primitiveShapeOwners;
                    if (retainedOwner.primitiveStatus ==
                        NifCollisionChainStatus::serializedReady) {
                        ++catalog.counters_.primitiveSerializedReadyOwners;
                    }
                    std::visit(
                        [&catalog](const auto& shape) {
                            using Shape = std::decay_t<decltype(shape)>;
                            if constexpr (std::is_same_v<
                                              Shape, NifBoxShapeRecord>) {
                                ++catalog.counters_.primitiveBoxOwners;
                            } else if constexpr (std::is_same_v<
                                                     Shape, NifSphereShapeRecord>) {
                                ++catalog.counters_.primitiveSphereOwners;
                            } else if constexpr (std::is_same_v<
                                                     Shape, NifCapsuleShapeRecord>) {
                                ++catalog.counters_.primitiveCapsuleOwners;
                            } else {
                                ++catalog.counters_.primitiveConvexVerticesOwners;
                            }
                        },
                        retainedOwner.primitiveChain->shape);
                } else if (retainedOwner.primitiveStatus ==
                           NifCollisionChainStatus::unsupportedPrimitiveShapeTopology ||
                           retainedOwner.primitiveStatus ==
                               NifCollisionChainStatus::unsupportedPrimitiveShape) {
                    ++catalog.counters_.primitiveUnsupportedShapeOwners;
                }
            }
        }
        catalog.storage_.estimatedOwnedBytes = budget.Used();
        NifCollisionAssetCatalogResult result;
        result.status = NifCollisionAssetCatalogStatus::ready;
        result.catalog = std::move(catalog);
        return result;
        } catch (const std::bad_alloc&) {
            NifCollisionAssetCatalogResult result;
            result.status = NifCollisionAssetCatalogStatus::allocationFailure;
            return result;
        } catch (const std::length_error&) {
            NifCollisionAssetCatalogResult result;
            result.status = NifCollisionAssetCatalogStatus::allocationFailure;
            return result;
        }
    }
}
