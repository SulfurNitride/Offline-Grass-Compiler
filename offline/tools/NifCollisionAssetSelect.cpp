#include "ogc/AssetSourceConfig.h"
#include "ogc/BaseObjectRecords.h"
#include "ogc/GrassSettings.h"
#include "ogc/NifCollisionAssetSelector.h"
#include "ogc/PlacedReferenceRecords.h"
#include "ogc/PluginScanner.h"
#include "ogc/RecordReader.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <new>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
    constexpr std::size_t kMaximumPluginBytes = 512u * 1024u * 1024u;
    constexpr std::size_t kMaximumTotalPluginBytes = 1024u * 1024u * 1024u;

    struct PluginInput
    {
        std::filesystem::path path;
        std::vector<std::byte> bytes;
        ogc::PluginIndex index;
        ogc::PluginHeader header;
    };

    struct Arguments
    {
        std::vector<std::string> assetSourceInputs;
        std::optional<std::filesystem::path> privateManifest;
        std::vector<std::filesystem::path> plugins;
    };

    [[nodiscard]] std::string JsonString(std::string_view value)
    {
        std::string result;
        result.reserve(value.size() + 2u);
        result.push_back('"');
        for (const auto character : value) {
            const auto byte = static_cast<unsigned char>(character);
            switch (character) {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default:
                if (byte < 0x20u) {
                    result += "\\u00";
                    constexpr char hex[] = "0123456789abcdef";
                    result.push_back(hex[(byte >> 4u) & 0x0Fu]);
                    result.push_back(hex[byte & 0x0Fu]);
                } else {
                    result.push_back(character);
                }
                break;
            }
        }
        result.push_back('"');
        return result;
    }

    [[nodiscard]] bool ReadFile(
        const std::filesystem::path& path,
        std::vector<std::byte>& bytes,
        std::string& error,
        std::size_t maximumBytes)
    {
        std::error_code statusError;
        const auto status = std::filesystem::symlink_status(path, statusError);
        if (statusError || !std::filesystem::is_regular_file(status)) {
            error = "plugin input is not a regular file";
            return false;
        }
        const auto fileSize = std::filesystem::file_size(path, statusError);
        if (statusError || fileSize > maximumBytes ||
            fileSize > static_cast<std::uintmax_t>(
                (std::numeric_limits<std::size_t>::max)())) {
            error = "plugin input exceeds the bounded read policy";
            return false;
        }
        try {
            bytes.resize(static_cast<std::size_t>(fileSize));
        } catch (const std::bad_alloc&) {
            error = "plugin input allocation failed";
            return false;
        }
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            error = "plugin input could not be opened";
            return false;
        }
        stream.read(
            reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        if (!stream && !bytes.empty()) {
            error = "plugin input could not be read";
            return false;
        }
        return true;
    }

    [[nodiscard]] std::string_view AssetStatusName(
        ogc::NifCollisionAssetStatus status) noexcept
    {
        using Status = ogc::NifCollisionAssetStatus;
        switch (status) {
        case Status::decoded: return "decoded";
        case Status::sceneGraphIncomplete: return "scene-graph-incomplete";
        case Status::assetNotFound: return "asset-not-found";
        case Status::assetReadFailed: return "asset-read-failed";
        case Status::invalidNifDirectory: return "invalid-nif-directory";
        case Status::invalidSceneGraph: return "invalid-scene-graph";
        }
        return "unknown";
    }

    [[nodiscard]] std::string_view ChainStatusName(
        ogc::NifCollisionChainStatus status) noexcept
    {
        using Status = ogc::NifCollisionChainStatus;
        switch (status) {
        case Status::serializedReady: return "serialized-ready";
        case Status::invalidDirectory: return "invalid-directory";
        case Status::invalidSceneGraph: return "invalid-scene-graph";
        case Status::invalidOwner: return "invalid-owner";
        case Status::ownerNotReachable: return "owner-not-reachable";
        case Status::absentCollisionAttachment: return "absent-collision";
        case Status::nullRequiredReference: return "null-required-reference";
        case Status::invalidBlockReference: return "invalid-block-reference";
        case Status::cyclicRequiredReference: return "cyclic-required-reference";
        case Status::wrongBlockType: return "wrong-block-type";
        case Status::truncatedBlock: return "truncated-block";
        case Status::excessiveCount: return "excessive-count";
        case Status::decodedStorageLimit: return "decoded-storage-limit";
        case Status::arithmeticOverflow: return "arithmetic-overflow";
        case Status::nonFiniteFloat: return "non-finite-float";
        case Status::invalidBoolean: return "invalid-boolean";
        case Status::trailingBlockBytes: return "trailing-block-bytes";
        case Status::unsupportedConstraints: return "unsupported-constraints";
        case Status::unsupportedNamedMaterials: return "unsupported-named-materials";
        case Status::unsupportedConvexPieces: return "unsupported-convex-pieces";
        }
        return "unknown";
    }

    [[nodiscard]] std::string_view SourceKindName(
        ogc::AssetSourceKind kind) noexcept
    {
        switch (kind) {
        case ogc::AssetSourceKind::inMemory: return "in-memory";
        case ogc::AssetSourceKind::looseFile: return "loose-file";
        case ogc::AssetSourceKind::bsaArchive: return "bsa-archive";
        }
        return "unknown";
    }

    [[nodiscard]] bool ParseArguments(
        int argc,
        char** argv,
        Arguments& result,
        std::string& error)
    {
        bool pluginBoundary = false;
        for (int argument = 1; argument < argc; ++argument) {
            const std::string_view value(argv[argument]);
            if (pluginBoundary) {
                result.plugins.emplace_back(value);
                continue;
            }
            if (value == "--asset-source") {
                if (++argument >= argc) {
                    error = "--asset-source requires loose=<dir> or bsa=<archive>";
                    return false;
                }
                result.assetSourceInputs.emplace_back(argv[argument]);
            } else if (value.starts_with("--asset-source=")) {
                result.assetSourceInputs.emplace_back(
                    value.substr(std::string_view("--asset-source=").size()));
            } else if (value == "--private-manifest") {
                if (++argument >= argc) {
                    error = "--private-manifest requires an output path";
                    return false;
                }
                result.privateManifest = std::filesystem::path(argv[argument]);
            } else if (value.starts_with("--private-manifest=")) {
                result.privateManifest = std::filesystem::path(
                    value.substr(std::string_view("--private-manifest=").size()));
            } else if (!value.empty() && value.front() == '-') {
                error = "unknown option before plugin inputs: " + std::string(value);
                return false;
            } else {
                pluginBoundary = true;
                result.plugins.emplace_back(value);
            }
        }
        if (result.plugins.empty()) {
            error = "at least one explicit plugin input is required";
            return false;
        }
        if (result.assetSourceInputs.empty()) {
            error = "at least one explicit asset source is required";
            return false;
        }
        return true;
    }

    void WriteChain(
        std::ostream& output,
        const ogc::NifSerializedCollisionChain& chain)
    {
        output << ",\"collision_object\":" << chain.collisionObject.blockIndex
               << ",\"rigid_body\":" << chain.rigidBody.blockIndex
               << ",\"rigid_type\":" << JsonString(chain.rigidBody.type)
               << ",\"mopp\":" << chain.mopp.blockIndex
               << ",\"mopp_scale_bits\":\"0x" << std::hex
               << std::bit_cast<std::uint32_t>(chain.mopp.scale) << std::dec
               << "\",\"mopp_offset_bits\":[";
        for (std::size_t index = 0u; index < chain.mopp.offset.size(); ++index) {
            if (index != 0u) output << ',';
            output << "\"0x" << std::hex
                   << std::bit_cast<std::uint32_t>(chain.mopp.offset[index])
                   << std::dec << '"';
        }
        output << "],\"mopp_opaque_bytes\":"
               << chain.mopp.opaqueData.size()
               << ",\"mopp_opaque_sha256\":"
               << JsonString(ogc::ComputeSha256(chain.mopp.opaqueData))
               << ",\"compressed_shape\":"
               << chain.compressedMeshShape.blockIndex
               << ",\"compressed_data\":"
               << chain.compressedMeshData.blockIndex
               << ",\"compressed_scaling_bits\":[";
        for (std::size_t index = 0u;
             index < chain.compressedMeshShape.scaling.size();
             ++index) {
            if (index != 0u) output << ',';
            output << "\"0x" << std::hex
                   << std::bit_cast<std::uint32_t>(
                          chain.compressedMeshShape.scaling[index])
                   << std::dec << '"';
        }
        output << "],\"data_counts\":{"
               << "\"materials32\":" << chain.compressedMeshData.materials32.size()
               << ",\"materials16\":" << chain.compressedMeshData.materials16.size()
               << ",\"materials8\":" << chain.compressedMeshData.materials8.size()
               << ",\"named_materials\":"
               << chain.compressedMeshData.namedMaterialCount
               << ",\"transforms\":" << chain.compressedMeshData.transforms.size()
               << ",\"big_vertices\":"
               << chain.compressedMeshData.bigVertices.size()
               << ",\"big_triangles\":"
               << chain.compressedMeshData.bigTriangles.size()
               << ",\"chunks\":" << chain.compressedMeshData.chunks.size()
               << ",\"convex_pieces\":"
               << chain.compressedMeshData.convexPieceCount
               << "},\"transform_fields\":[";
        for (std::size_t index = 0u;
             index < chain.compressedMeshData.transforms.size();
             ++index) {
            if (index != 0u) output << ',';
            const auto& transform = chain.compressedMeshData.transforms[index];
            output << "{\"translation_bits\":[";
            for (std::size_t component = 0u;
                 component < transform.translation.size();
                 ++component) {
                if (component != 0u) output << ',';
                output << "\"0x" << std::hex
                       << std::bit_cast<std::uint32_t>(
                              transform.translation[component])
                       << std::dec << '"';
            }
            output << "],\"rotation_bits\":[";
            for (std::size_t component = 0u;
                 component < transform.rotation.size();
                 ++component) {
                if (component != 0u) output << ',';
                output << "\"0x" << std::hex
                       << std::bit_cast<std::uint32_t>(
                              transform.rotation[component])
                       << std::dec << '"';
            }
            output << "]}";
        }
        output << "],\"chunk_transform_indices\":[";
        for (std::size_t index = 0u;
             index < chain.compressedMeshData.chunks.size();
             ++index) {
            if (index != 0u) output << ',';
            output << chain.compressedMeshData.chunks[index].transformIndex;
        }
        output << "],\"semantic_blockers\":"
               << static_cast<std::uint32_t>(chain.semanticBlockers);
    }

    void WritePrivateManifest(
        const std::filesystem::path& path,
        const ogc::NifCollisionAssetCatalog& catalog,
        const ogc::WinningRecordIndex& winningIndex)
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        if (!output) {
            throw std::runtime_error("private manifest could not be opened");
        }
        const auto bindings = catalog.Bindings();
        for (const auto& binding : bindings) {
            const auto* asset = catalog.Asset(binding.assetIndex);
            const auto winner = winningIndex.EntryAt(binding.base);
            if (asset == nullptr || !winner) {
                throw std::runtime_error(
                    "catalog binding lacks a winning record or asset entry");
            }
            output << "{\"base_plugin\":" << JsonString(winner->plugin)
                   << ",\"base_local_id\":" << winner->localId
                   << ",\"winning_record_id\":" << binding.base.value
                   << ",\"model_path\":"
                   << JsonString(asset->normalizedModelPath)
                   << ",\"asset_status\":"
                   << JsonString(AssetStatusName(asset->status))
                   << ",\"asset_bytes\":" << asset->assetBytes
                   << ",\"asset_sha256\":" << JsonString(asset->assetSha256)
                   << ",\"directory_status\":"
                   << static_cast<std::uint32_t>(asset->directoryStatus)
                   << ",\"scene_graph_status\":"
                   << static_cast<std::uint32_t>(asset->sceneGraphStatus)
                   << ",\"root_count\":" << asset->rootCount
                   << ",\"reachable_av_objects\":"
                   << asset->reachableAvObjectCount
                   << ",\"owners\":[";
            for (std::size_t ownerIndex = 0u;
                 ownerIndex < asset->collisionOwners.size();
                 ++ownerIndex) {
                if (ownerIndex != 0u) output << ',';
                const auto& owner = asset->collisionOwners[ownerIndex];
                output << "{\"owner_block\":" << owner.ownerBlockIndex
                       << ",\"chain_status\":"
                       << JsonString(ChainStatusName(owner.status));
                if (owner.chain) {
                    WriteChain(output, *owner.chain);
                }
                output << ",\"error\":" << JsonString(owner.error) << '}';
            }
            output << "]";
            if (asset->provenance) {
                output << ",\"provenance_kind\":"
                       << JsonString(SourceKindName(asset->provenance->kind))
                       << ",\"provenance_source\":"
                       << JsonString(asset->provenance->sourceName)
                       << ",\"provenance_location\":"
                       << JsonString(asset->provenance->location);
            }
            output << ",\"error\":" << JsonString(asset->error) << "}\n";
        }
        if (!output) {
            throw std::runtime_error("private manifest write failed");
        }
    }
}

int main(int argc, char** argv)
{
    try {
        Arguments arguments;
        std::string error;
        if (!ParseArguments(argc, argv, arguments, error)) {
            std::cerr << "offline_nif_collision_asset_select: " << error << '\n';
            return EXIT_FAILURE;
        }

        std::vector<PluginInput> inputs;
        inputs.reserve(arguments.plugins.size());
        std::size_t totalPluginBytes = 0u;
        for (const auto& path : arguments.plugins) {
            PluginInput input{};
            input.path = path;
            if (!ReadFile(path, input.bytes, error, kMaximumPluginBytes)) {
                std::cerr << path << ": " << error << '\n';
                return EXIT_FAILURE;
            }
            if (input.bytes.size() >
                (std::numeric_limits<std::size_t>::max)() - totalPluginBytes) {
                std::cerr << "total plugin input size overflows\n";
                return EXIT_FAILURE;
            }
            totalPluginBytes += input.bytes.size();
            if (totalPluginBytes > kMaximumTotalPluginBytes) {
                std::cerr << "total plugin input exceeds bounded read policy\n";
                return EXIT_FAILURE;
            }
            auto scan = ogc::ScanPlugin(input.bytes);
            if (!scan) {
                std::cerr << path << ": scan failed at 0x" << std::hex
                          << scan.errorOffset << std::dec << ": " << scan.error
                          << '\n';
                return EXIT_FAILURE;
            }
            input.index = std::move(scan.index);
            auto header = ogc::DecodePluginHeader(
                input.bytes,
                input.index,
                path.filename().string());
            if (!header) {
                std::cerr << path << ": " << header.error << '\n';
                return EXIT_FAILURE;
            }
            input.header = std::move(header.value);
            inputs.push_back(std::move(input));
        }

        std::vector<ogc::PluginHeader> headers;
        std::vector<ogc::PluginIndex> indexes;
        std::vector<std::span<const std::byte>> pluginViews;
        headers.reserve(inputs.size());
        indexes.reserve(inputs.size());
        pluginViews.reserve(inputs.size());
        for (const auto& input : inputs) {
            headers.push_back(input.header);
            indexes.push_back(input.index);
            pluginViews.emplace_back(input.bytes);
        }
        const auto winners = ogc::ResolveWinningRecords(headers, indexes);
        if (!winners) {
            std::cerr << "winning-record resolution failed: " << winners.error
                      << '\n';
            return EXIT_FAILURE;
        }
        const auto resolver = ogc::FormIdResolver::Create(headers);
        if (!resolver) {
            std::cerr << "FormID resolver creation failed: " << resolver.error
                      << '\n';
            return EXIT_FAILURE;
        }
        const auto winningIndex = ogc::WinningRecordIndex::Create(
            winners.value,
            indexes,
            resolver.value);
        if (!winningIndex) {
            std::cerr << "winning index creation failed: " << winningIndex.error
                      << '\n';
            return EXIT_FAILURE;
        }
        const auto references = ogc::BuildWinningPlacedReferenceInventory(
            pluginViews,
            indexes,
            resolver.value,
            winningIndex.value);
        if (!references) {
            std::cerr << "placed-reference inventory failed: "
                      << references.error << '\n';
            return EXIT_FAILURE;
        }
        const auto baseObjects = ogc::BuildWinningBaseObjectInventory(
            pluginViews,
            indexes,
            winningIndex.value,
            references.value);
        if (!baseObjects) {
            std::cerr << "base-object inventory failed: " << baseObjects.error
                      << '\n';
            return EXIT_FAILURE;
        }
        const auto selection = ogc::BuildNifCollisionAssetRequests(
            baseObjects.value.entries,
            winningIndex.value);
        if (!selection) {
            std::cerr << "collision asset selection failed at inventory entry "
                      << selection.entryIndex << ": " << selection.error << '\n';
            return EXIT_FAILURE;
        }
        std::vector<std::string_view> sourceInputs;
        sourceInputs.reserve(arguments.assetSourceInputs.size());
        for (const auto& source : arguments.assetSourceInputs)
            sourceInputs.emplace_back(source);
        const auto parsedSources = ogc::ParseExplicitAssetSourceSpecs(sourceInputs);
        if (!parsedSources) {
            std::cerr << "asset source parse failed: " << parsedSources.error
                      << '\n';
            return EXIT_FAILURE;
        }
        const auto sources = ogc::CreateExplicitAssetSources(
            parsedSources.specifications);
        if (!sources) {
            std::cerr << "asset source creation failed: " << sources.error << '\n';
            return EXIT_FAILURE;
        }
        const auto catalog = ogc::BuildNifCollisionAssetCatalog(
            selection.requests,
            sources.sources);
        if (!catalog) {
            std::cerr << "collision asset catalog failed at request "
                      << catalog.requestIndex << ": " << catalog.error << '\n';
            return EXIT_FAILURE;
        }
        if (arguments.privateManifest) {
            WritePrivateManifest(
                *arguments.privateManifest,
                catalog.catalog,
                winningIndex.value);
        }

        const auto& counts = catalog.catalog.Counters();
        std::cout << "{\"diagnostic_schema\":1,\"event\":\"collision-asset-selection\""
                  << ",\"plugin_count\":" << inputs.size()
                  << ",\"winning_records\":" << winners.value.size()
                  << ",\"placed_reference_entries\":"
                  << references.value.entries.size()
                  << ",\"base_inventory_entries\":"
                  << baseObjects.value.entries.size()
                  << ",\"decoded_models\":"
                  << selection.counters.decodedModels
                  << ",\"selected_requests\":"
                  << selection.counters.selectedRequests
                  << ",\"distinct_assets\":" << counts.distinctAssets
                  << ",\"assets_decoded\":" << counts.assetsDecoded
                  << ",\"assets_incomplete\":" << counts.assetsIncomplete
                  << ",\"assets_not_found\":" << counts.assetsNotFound
                  << ",\"asset_read_failures\":" << counts.assetReadFailures
                  << ",\"invalid_directories\":" << counts.invalidDirectories
                  << ",\"invalid_scene_graphs\":" << counts.invalidSceneGraphs
                  << ",\"reachable_av_objects\":"
                  << counts.reachableAvObjects
                  << ",\"collision_owners\":" << counts.collisionOwners
                  << ",\"serialized_ready_owners\":"
                  << counts.serializedReadyOwners
                  << ",\"catalog_owned_bytes\":"
                  << catalog.catalog.Storage().estimatedOwnedBytes << "}\n";
        return EXIT_SUCCESS;
    } catch (const std::bad_alloc&) {
        std::cerr << "offline_nif_collision_asset_select: allocation failure\n";
        return EXIT_FAILURE;
    } catch (const std::exception& exception) {
        std::cerr << "offline_nif_collision_asset_select: " << exception.what()
                  << '\n';
        return EXIT_FAILURE;
    }
}
