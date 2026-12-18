#include "ogc/AssetSourceConfig.h"
#include "ogc/BaseObjectRecords.h"
#include "ogc/CollisionAuthoringInventory.h"
#include "ogc/EnableStateGraph.h"
#include "ogc/GrassSettings.h"
#include "ogc/Json.h"
#include "ogc/NifCollisionAssetSelector.h"
#include "ogc/NifCollisionCellScene.h"
#include "ogc/PhysicalReferenceIndex.h"
#include "ogc/NifCollisionOwnerAttachment.h"
#include "ogc/NifNestedCapsulePlacementDiagnostic.h"
#include "ogc/NifNativeCapsulePlacementDiagnostic.h"
#include "ogc/NifCollisionReferencePlacement.h"
#include "ogc/NifCollisionReferencePlacementJson.h"
#include "ogc/PlacedReferenceRecords.h"
#include "ogc/PrivateOutput.h"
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
#include <sstream>
#include <streambuf>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    constexpr std::size_t kMaximumPluginBytes = 512u * 1024u * 1024u;
    constexpr std::size_t kMaximumTotalPluginBytes = 1024u * 1024u * 1024u;
    constexpr std::size_t kMaximumPrivateManifestBytes =
        512u * 1024u * 1024u;

    class BoundedStreamBuf final : public std::streambuf
    {
    public:
        explicit BoundedStreamBuf(std::size_t maximum) : maximum_(maximum) {}

        [[nodiscard]] bool Failed() const noexcept { return failed_; }
        [[nodiscard]] std::string_view View() const noexcept { return bytes_; }

    protected:
        std::streamsize xsputn(
            const char* source,
            std::streamsize count) override
        {
            if (count < 0 || static_cast<std::size_t>(count) >
                    maximum_ - (bytes_.size() <= maximum_ ? bytes_.size() : maximum_)) {
                failed_ = true;
                return 0;
            }
            try {
                bytes_.append(source, static_cast<std::size_t>(count));
                return count;
            } catch (const std::bad_alloc&) {
                failed_ = true;
                return 0;
            } catch (const std::length_error&) {
                failed_ = true;
                return 0;
            }
        }

        int_type overflow(int_type value = traits_type::eof()) override
        {
            if (traits_type::eq_int_type(value, traits_type::eof()))
                return traits_type::not_eof(value);
            const char character = traits_type::to_char_type(value);
            return xsputn(&character, 1) == 1 ? value : traits_type::eof();
        }

    private:
        std::size_t maximum_{};
        std::string bytes_;
        bool failed_{};
    };

    struct PluginInput
    {
        std::filesystem::path path;
        std::vector<std::byte> bytes;
        ogc::PluginIndex index;
        ogc::PluginHeader header;
    };

    // Both private-manifest options require caller-controlled target
    // directories that untrusted concurrent actors cannot write or namespace-
    // mutate. The path-based writer deliberately does not claim to prove this
    // trust or defend against post-create namespace races.
    struct Arguments
    {
        std::vector<std::string> assetSourceInputs;
        std::optional<std::filesystem::path> privateManifest;
        std::optional<std::filesystem::path> privateReferenceManifest;
        std::optional<std::filesystem::path> privateReferencePlacementManifest;
        bool cellSceneCensus{};
        bool catalogOnly{};
        bool nestedCapsulePlacementDiagnostic{};
        bool help{};
        bool version{};
        std::vector<std::filesystem::path> plugins;
    };

    struct CellSceneCensus
    {
        std::size_t examinedCells{};
        std::size_t readyCandidateCells{};
        std::size_t readyExcludedOnlyCells{};
        std::size_t readyReferences{};
        std::size_t triangles{};
        std::size_t nativeMergeUnknownCells{};
        std::size_t unsupportedCellIdentity{};
        std::size_t incompleteDirectReferences{};
        std::size_t incompletePhysicalBlocked{};
        std::size_t incompleteAssetUnavailable{};
        std::size_t incompleteOwnerUnavailable{};
        std::size_t incompleteOwnerPrimitiveReady{};
        std::size_t incompleteOwnerPrimitiveBox{};
        std::size_t incompleteOwnerPrimitiveSphere{};
        std::size_t incompleteOwnerPrimitiveCapsule{};
        std::size_t incompleteOwnerPrimitiveConvexVertices{};
        std::size_t incompleteOwnerPrimitiveUnknownKind{};
        std::size_t incompleteOwnerPrimitiveNotReady{};
        std::size_t incompletePlacementFailure{};
        std::size_t unsupportedCollisionLayer{};
        std::size_t resourceLimit{};
        std::size_t allocationFailure{};
    };

    [[nodiscard]] std::string HelpText()
    {
        return "OfflineGrassCore " OGC_VERSION
            "\nUsage: offline_nif_collision_asset_select [options]"
            " --asset-source <loose=DIR|bsa=FILE> PLUGIN...\n"
            "Options:\n"
            "  -h, --help\n"
            "  --version\n"
            "  --asset-source <loose=DIR|bsa=FILE>\n"
            "  --private-manifest PATH\n"
            "  --private-reference-manifest PATH\n"
            "  --private-reference-placement-manifest PATH\n"
            "  --cell-scene-census (measure bounded normalized direct slices;\n"
            "                       never claims native scene completeness)\n"
            "  --nested-capsule-placement-diagnostic (emit bounded project-\n"
            "                       normalized nested-capsule aggregates only)\n"
            "  --catalog-only (emit bounded catalog aggregates and skip authoring;\n"
            "                mutually exclusive with all private-output options)\n";
    }

    [[nodiscard]] std::string JsonString(std::string_view value)
    {
        return ogc::EscapeJsonString(value);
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
        case Status::unsupportedPrimitiveShapeTopology:
            return "unsupported-primitive-shape-topology";
        case Status::unsupportedPrimitiveShape: return "unsupported-primitive-shape";
        }
        return "unknown";
    }

    [[nodiscard]] std::string_view LocalGeometryStatusName(
        ogc::CollisionAuthoringLocalGeometryStatus status) noexcept
    {
        using Status = ogc::CollisionAuthoringLocalGeometryStatus;
        switch (status) {
        case Status::notAttempted: return "not-attempted";
        case Status::ready: return "ready";
        case Status::notDemanded: return "not-demanded";
        case Status::catalogUnavailable: return "catalog-unavailable";
        case Status::zeroCollisionOwners: return "zero-collision-owners";
        case Status::multipleCollisionOwners: return "multiple-collision-owners";
        case Status::ownerNotReady: return "owner-not-ready";
        case Status::invalidInput: return "invalid-input";
        case Status::malformedInput: return "malformed-input";
        case Status::invalidIndex: return "invalid-index";
        case Status::unsupportedTransform: return "unsupported-transform";
        case Status::unsupportedReference: return "unsupported-reference";
        case Status::nonFiniteCoordinate: return "non-finite-coordinate";
        case Status::degenerateTriangle: return "degenerate-triangle";
        case Status::arithmeticOverflow: return "arithmetic-overflow";
        case Status::resourceLimit: return "resource-limit";
        case Status::allocationFailure: return "allocation-failure";
        }
        return "unknown";
    }

    [[nodiscard]] std::string_view PrimitiveAuthoringStatusName(
        ogc::CollisionAuthoringPrimitiveStatus status) noexcept
    {
        using Status = ogc::CollisionAuthoringPrimitiveStatus;
        switch (status) {
        case Status::notAttempted: return "not-attempted";
        case Status::serializedReady: return "serialized-ready";
        case Status::catalogUnavailable: return "catalog-unavailable";
        case Status::zeroCollisionOwners: return "zero-collision-owners";
        case Status::multipleCollisionOwners: return "multiple-collision-owners";
        case Status::ownerNotReady: return "owner-not-ready";
        case Status::invalidInput: return "invalid-input";
        case Status::resourceLimit: return "resource-limit";
        case Status::allocationFailure: return "allocation-failure";
        }
        return "unknown";
    }

    [[nodiscard]] std::string_view PrimitiveKindName(
        ogc::NifPrimitiveShapeKind kind) noexcept
    {
        switch (kind) {
        case ogc::NifPrimitiveShapeKind::box: return "box";
        case ogc::NifPrimitiveShapeKind::sphere: return "sphere";
        case ogc::NifPrimitiveShapeKind::capsule: return "capsule";
        case ogc::NifPrimitiveShapeKind::convexVertices: return "convex-vertices";
        }
        return "unknown";
    }

    [[nodiscard]] std::string_view MembershipStatusName(
        ogc::CollisionAuthoringMembershipStatus status) noexcept
    {
        using Status = ogc::CollisionAuthoringMembershipStatus;
        switch (status) {
        case Status::directCellCandidate: return "direct-cell-candidate";
        case Status::blockedCell: return "blocked-cell";
        case Status::unsupportedActorCollision: return "unsupported-actor-collision";
        case Status::persistentAttachmentUnknown: return "persistent-attachment-unknown";
        case Status::visibleDistantAttachmentUnknown: return "visible-distant-attachment-unknown";
        case Status::unsupportedGroup: return "unsupported-group";
        }
        return "unknown";
    }

    [[nodiscard]] std::string_view OwnerAttachmentStatusName(
        ogc::NifCollisionOwnerAttachmentStatus status) noexcept
    {
        using Status = ogc::NifCollisionOwnerAttachmentStatus;
        switch (status) {
        case Status::normalizedOwnerSpaceReady: return "normalized-owner-space-ready";
        case Status::localGeometryUnavailable: return "local-geometry-unavailable";
        case Status::invalidInput: return "invalid-input";
        case Status::catalogUnavailable: return "catalog-unavailable";
        case Status::zeroCollisionOwners: return "zero-collision-owners";
        case Status::multipleCollisionOwners: return "multiple-collision-owners";
        case Status::ownerNotReady: return "owner-not-ready";
        case Status::ownerMismatch: return "owner-mismatch";
        case Status::malformedPath: return "malformed-path";
        case Status::emptyGeometry: return "empty-geometry";
        case Status::nonFiniteInput: return "non-finite-input";
        case Status::nonFiniteOutput: return "non-finite-output";
        case Status::floatRangeOverflow: return "float-range-overflow";
        case Status::degenerateAfterFloatConversion: return "degenerate-after-float-conversion";
        case Status::arithmeticOverflow: return "arithmetic-overflow";
        case Status::resourceLimit: return "resource-limit";
        case Status::allocationFailure: return "allocation-failure";
        }
        return "unknown";
    }

    [[nodiscard]] std::string_view OwnerPathStatusName(
        ogc::NifCollisionOwnerPathStatus status) noexcept
    {
        using Status = ogc::NifCollisionOwnerPathStatus;
        switch (status) {
        case Status::notAttempted: return "not-attempted";
        case Status::complete: return "complete";
        case Status::unavailable: return "unavailable";
        case Status::invalid: return "invalid";
        case Status::resourceLimit: return "resource-limit";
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

    [[nodiscard]] bool ValidateModeCompatibility(
        const Arguments& arguments,
        std::string& error)
    {
        if (arguments.catalogOnly && arguments.privateManifest) {
            error = "--catalog-only cannot be combined with --private-manifest";
            return false;
        }
        if (arguments.catalogOnly && arguments.privateReferenceManifest) {
            error =
                "--catalog-only cannot be combined with --private-reference-manifest";
            return false;
        }
        if (arguments.catalogOnly && arguments.privateReferencePlacementManifest) {
            error = "--catalog-only cannot be combined with "
                    "--private-reference-placement-manifest";
            return false;
        }
        if (arguments.catalogOnly && arguments.cellSceneCensus) {
            error = "--catalog-only cannot be combined with --cell-scene-census";
            return false;
        }
        if (arguments.nestedCapsulePlacementDiagnostic &&
            arguments.catalogOnly) {
            error = "--nested-capsule-placement-diagnostic cannot be combined with --catalog-only";
            return false;
        }
        if (arguments.nestedCapsulePlacementDiagnostic &&
            arguments.cellSceneCensus) {
            error = "--nested-capsule-placement-diagnostic cannot be combined with --cell-scene-census";
            return false;
        }
        if (arguments.nestedCapsulePlacementDiagnostic &&
            (arguments.privateManifest || arguments.privateReferenceManifest ||
             arguments.privateReferencePlacementManifest)) {
            error = "--nested-capsule-placement-diagnostic cannot be combined with private output";
            return false;
        }
        return true;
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
            if (value == "-h" || value == "--help") {
                result.help = true;
            } else if (value == "--version") {
                result.version = true;
            } else if (value == "--catalog-only") {
                result.catalogOnly = true;
            } else if (value == "--nested-capsule-placement-diagnostic") {
                result.nestedCapsulePlacementDiagnostic = true;
            } else if (value == "--cell-scene-census") {
                result.cellSceneCensus = true;
            } else if (value == "--asset-source") {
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
            } else if (value == "--private-reference-manifest") {
                if (++argument >= argc) {
                    error = "--private-reference-manifest requires an output path";
                    return false;
                }
                result.privateReferenceManifest =
                    std::filesystem::path(argv[argument]);
            } else if (value.starts_with("--private-reference-manifest=")) {
                result.privateReferenceManifest = std::filesystem::path(
                    value.substr(std::string_view(
                        "--private-reference-manifest=").size()));
            } else if (value == "--private-reference-placement-manifest") {
                if (result.privateReferencePlacementManifest) {
                    error = "--private-reference-placement-manifest may occur only once";
                    return false;
                }
                if (++argument >= argc ||
                    std::string_view(argv[argument]).empty() ||
                    std::string_view(argv[argument]).starts_with('-')) {
                    error = "--private-reference-placement-manifest requires an output path";
                    return false;
                }
                result.privateReferencePlacementManifest =
                    std::filesystem::path(argv[argument]);
            } else if (value.starts_with("--private-reference-placement-manifest=")) {
                if (result.privateReferencePlacementManifest) {
                    error = "--private-reference-placement-manifest may occur only once";
                    return false;
                }
                const auto path = value.substr(std::string_view(
                    "--private-reference-placement-manifest=").size());
                if (path.empty()) {
                    error = "--private-reference-placement-manifest requires an output path";
                    return false;
                }
                result.privateReferencePlacementManifest =
                    std::filesystem::path(path);
            } else if (!value.empty() && value.front() == '-') {
                error = "unknown option before plugin inputs: " + std::string(value);
                return false;
            } else {
                pluginBoundary = true;
                result.plugins.emplace_back(value);
            }
        }
        if (!ValidateModeCompatibility(result, error)) return false;
        if (result.help || result.version) return true;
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

    [[nodiscard]] std::string_view PrimitiveShapeName(
        const ogc::NifPrimitiveShape& shape) noexcept
    {
        return std::visit(
            [](const auto& value) -> std::string_view {
                using Shape = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<Shape, ogc::NifBoxShapeRecord>)
                    return "box";
                if constexpr (std::is_same_v<Shape, ogc::NifSphereShapeRecord>)
                    return "sphere";
                if constexpr (std::is_same_v<Shape, ogc::NifCapsuleShapeRecord>)
                    return "capsule";
                return "convex-vertices";
            },
            shape);
    }

    void WritePrimitiveChain(
        std::ostream& output,
        const ogc::NifSerializedPrimitiveCollisionChain& chain)
    {
        const auto writeFloatBits = [&output](float value) {
            output << "\"0x" << std::hex
                   << std::bit_cast<std::uint32_t>(value)
                   << std::dec << '"';
        };
        output << ",\"primitive_collision_object\":"
               << chain.collisionObject.blockIndex
               << ",\"primitive_rigid_body\":"
               << chain.rigidBody.blockIndex
               << ",\"primitive_rigid_type\":"
               << JsonString(chain.rigidBody.type)
               << ",\"primitive_rigid_translation_bits\":[";
        for (std::size_t component = 0u;
             component < chain.rigidBody.translation.size(); ++component) {
            if (component != 0u) output << ',';
            writeFloatBits(chain.rigidBody.translation[component]);
        }
        output << "],\"primitive_rigid_rotation_bits\":[";
        for (std::size_t component = 0u;
             component < chain.rigidBody.rotation.size(); ++component) {
            if (component != 0u) output << ',';
            writeFloatBits(chain.rigidBody.rotation[component]);
        }
        output << ']'
               << ",\"primitive_shape\":{\"kind\":"
               << JsonString(PrimitiveShapeName(chain.shape));
        std::visit(
            [&output](const auto& shape) {
                using Shape = std::decay_t<decltype(shape)>;
                output << ",\"block\":" << shape.blockIndex
                       << ",\"material\":" << shape.material;
                if constexpr (requires { shape.verts; shape.normals; }) {
                    output << ",\"verts\":" << shape.verts.size()
                           << ",\"normals\":" << shape.normals.size();
                } else if constexpr (
                    std::is_same_v<Shape, ogc::NifCapsuleShapeRecord>) {
                    const auto writeBits = [&output](float value) {
                        output << "\"0x" << std::hex
                               << std::bit_cast<std::uint32_t>(value)
                               << std::dec << '"';
                    };
                    output << ",\"radius_bits\":";
                    writeBits(shape.radius);
                    output << ",\"point1_bits\":[";
                    writeBits(shape.point1[0]);
                    output << ',';
                    writeBits(shape.point1[1]);
                    output << ',';
                    writeBits(shape.point1[2]);
                    output << "],\"radius1_bits\":";
                    writeBits(shape.radius1);
                    output << ",\"point2_bits\":[";
                    writeBits(shape.point2[0]);
                    output << ',';
                    writeBits(shape.point2[1]);
                    output << ',';
                    writeBits(shape.point2[2]);
                    output << "],\"radius2_bits\":";
                    writeBits(shape.radius2);
                }
            },
            chain.shape);
        output << "},\"primitive_semantic_blockers\":"
               << static_cast<std::uint32_t>(chain.semanticBlockers);
    }

    void WritePrivateManifest(
        const std::filesystem::path& path,
        const ogc::NifCollisionAssetCatalog& catalog,
        const ogc::WinningRecordIndex& winningIndex,
        const ogc::NifCollisionOwnerAttachmentIndex& attachments)
    {
        BoundedStreamBuf storage(kMaximumPrivateManifestBytes);
        std::ostream output(&storage);
        const auto bindings = catalog.Bindings();
        for (const auto& binding : bindings) {
            const auto* asset = catalog.Asset(binding.assetIndex);
            const auto winner = winningIndex.EntryAt(binding.base);
            if (asset == nullptr || !winner) {
                throw std::runtime_error(
                    "catalog binding lacks a winning record or asset entry");
            }
            output << "{\"manifest_schema\":3,\"base_plugin\":"
                   << JsonString(winner->plugin)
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
                output << ",\"primitive_chain_status\":"
                       << JsonString(ChainStatusName(owner.primitiveStatus));
                if (owner.primitiveChain) {
                    WritePrimitiveChain(output, *owner.primitiveChain);
                }
                output << ",\"error\":" << JsonString(owner.error)
                       << ",\"primitive_error\":"
                       << JsonString(owner.primitiveError) << '}';
            }
            output << "]";
            const auto* attachment = attachments.Entry(binding.assetIndex);
            if (attachment == nullptr) {
                throw std::runtime_error(
                    "private manifest lacks owner attachment entry");
            }
            const auto& normalized = attachment->attachment;
            output << ",\"normalized_owner_space_status\":"
                   << JsonString(OwnerAttachmentStatusName(normalized.status))
                   << ",\"normalized_owner_space_ready\":"
                   << (normalized.status ==
                               ogc::NifCollisionOwnerAttachmentStatus::normalizedOwnerSpaceReady ?
                           "true" : "false")
                   << ",\"normalized_owner_space_path_status\":"
                   << JsonString(OwnerPathStatusName(normalized.pathStatus))
                   << ",\"normalized_owner_space_owner_block\":"
                   << normalized.ownerBlockIndex
                   << ",\"normalized_owner_space_semantic_blockers\":"
                   << static_cast<std::uint32_t>(normalized.semanticBlockers)
                   << ",\"normalized_owner_space_world_transform_unknown\":"
                   << ((static_cast<std::uint32_t>(normalized.semanticBlockers) &
                        static_cast<std::uint32_t>(
                            ogc::NifCollisionSemanticBlocker::worldTransformCompositionUnknown)) != 0u ?
                           "true" : "false")
                   << ",\"normalized_owner_space_target_body_unknown\":"
                   << ((static_cast<std::uint32_t>(normalized.semanticBlockers) &
                        static_cast<std::uint32_t>(
                            ogc::NifCollisionSemanticBlocker::targetBodyAssociationUnknown)) != 0u ?
                           "true" : "false")
                   << ",\"normalized_owner_space_triangle_count\":"
                   << normalized.triangles.size()
                   << ",\"normalized_owner_space_geometry_sha256\":";
            if (normalized.status ==
                    ogc::NifCollisionOwnerAttachmentStatus::normalizedOwnerSpaceReady &&
                !normalized.geometryDigest.empty()) {
                output << JsonString(normalized.geometryDigest);
            } else {
                output << "null";
            }
            output
                   << ",\"normalized_owner_space_error\":"
                   << JsonString(normalized.error)
                   << ",\"normalized_owner_space_path\":[";
            auto ownerPath = std::span<const ogc::NifCollisionOwnerPathElement>(
                normalized.rootToOwnerPath);
            if (ownerPath.empty() && asset->collisionOwners.size() == 1u &&
                asset->collisionOwners.front().pathStatus ==
                    ogc::NifCollisionOwnerPathStatus::complete) {
                ownerPath = asset->collisionOwners.front().rootToOwnerPath;
            }
            for (std::size_t pathIndex = 0u;
                 pathIndex < ownerPath.size(); ++pathIndex) {
                if (pathIndex != 0u) output << ',';
                const auto& element = ownerPath[pathIndex];
                output << "{\"block\":" << element.blockIndex
                       << ",\"parent\":" << element.parentBlockIndex
                       << ",\"translation_bits\":[";
                for (std::size_t component = 0u;
                     component < element.transform.translation.size(); ++component) {
                    if (component != 0u) output << ',';
                    output << "\"0x" << std::hex
                           << std::bit_cast<std::uint32_t>(
                                  element.transform.translation[component])
                           << std::dec << '"';
                }
                output << "],\"rotation_bits\":[";
                for (std::size_t component = 0u;
                     component < element.transform.rotation.size(); ++component) {
                    if (component != 0u) output << ',';
                    output << "\"0x" << std::hex
                           << std::bit_cast<std::uint32_t>(
                                  element.transform.rotation[component])
                           << std::dec << '"';
                }
                output << "],\"scale_bits\":\"0x" << std::hex
                       << std::bit_cast<std::uint32_t>(element.transform.scale)
                       << std::dec << "\"}";
            }
            output << ']';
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
        std::string error;
        if (storage.Failed() || !output) {
            throw std::runtime_error("private manifest exceeds bounded serializer limit");
        }
        if (!ogc::WriteAtomicPrivateFile(path, storage.View(), error)) {
            throw std::runtime_error(error);
        }
    }

    void WritePrivateReferenceManifest(
        const std::filesystem::path& path,
        const ogc::CollisionAuthoringInventory& inventory)
    {
        BoundedStreamBuf storage(kMaximumPrivateManifestBytes);
        std::ostream output(&storage);
        const auto cells = inventory.Cells();
        for (std::size_t cellIndex = 0u; cellIndex < cells.size(); ++cellIndex) {
            const auto& cell = cells[cellIndex];
            output << "{\"event\":\"collision-authoring-cell\",\"cell_id\":"
                   << cell.cell.value << ",\"worldspace_id\":";
            if (cell.worldspace) output << cell.worldspace->value;
            else output << "null";
            output << ",\"coordinates\":";
            if (cell.coordinates) {
                output << '[' << (*cell.coordinates)[0] << ','
                       << (*cell.coordinates)[1] << ']';
            } else {
                output << "null";
            }
            output << ",\"raw_blockers\":"
                   << static_cast<std::uint32_t>(cell.rawBlockers)
                   << ",\"effective_blockers\":"
                   << static_cast<std::uint32_t>(cell.effectiveBlockers)
                   << ",\"references\":[";
            const auto references = inventory.ReferencesForCell(cellIndex);
            for (std::size_t referenceIndex = 0u;
                 referenceIndex < references.size(); ++referenceIndex) {
                if (referenceIndex != 0u) output << ',';
                const auto& reference = references[referenceIndex];
                output << "{\"reference_id\":" << reference.reference.value
                       << ",\"base_id\":" << reference.base.value
                       << ",\"group\":"
                       << static_cast<unsigned>(reference.childGroupType)
                       << ",\"kind\":"
                       << JsonString(reference.kind ==
                                ogc::PhysicalReferenceKind::npc ?
                            "npc" : "object")
                       << ",\"membership\":"
                       << JsonString(MembershipStatusName(reference.membership))
                       << ",\"has_enable_parent\":"
                       << (reference.hasEnableParent ? "true" : "false")
                       << ",\"initially_disabled\":"
                       << (reference.initiallyDisabled ? "true" : "false")
                       << ",\"raw_blockers\":"
                       << static_cast<std::uint32_t>(reference.rawBlockers)
                       << ",\"effective_blockers\":"
                       << static_cast<std::uint32_t>(reference.effectiveBlockers)
                       << ",\"asset_index\":";
                if (reference.assetIndex) output << *reference.assetIndex;
                else output << "null";
                output << ",\"local_geometry_status\":"
                       << JsonString(LocalGeometryStatusName(
                              reference.localGeometryStatus));
                output << ",\"local_geometry_demanded\":"
                       << (reference.localGeometryDemanded ? "true" : "false");
                output << ",\"primitive_serialized_status\":"
                       << JsonString(PrimitiveAuthoringStatusName(
                              reference.primitiveSerializedStatus));
                if (reference.assetIndex) {
                    const auto* asset = inventory.Asset(*reference.assetIndex);
                    if (asset == nullptr) {
                        throw std::runtime_error(
                            "reference manifest asset index is invalid");
                    }
                    output << ",\"model_path\":"
                           << JsonString(asset->normalizedModelPath)
                           << ",\"catalog_status\":"
                           << JsonString(AssetStatusName(asset->catalogStatus))
                           << ",\"decoder_status\":"
                           << static_cast<unsigned>(asset->decoderStatus)
                           << ",\"asset_local_geometry_status\":"
                           << JsonString(LocalGeometryStatusName(
                                  asset->localGeometryStatus))
                           << ",\"asset_local_geometry_demanded\":"
                           << (asset->localGeometryDemanded ? "true" : "false")
                           << ",\"local_geometry_error\":"
                           << JsonString(asset->localGeometryError)
                           << ",\"semantic_blockers\":"
                           << static_cast<std::uint32_t>(asset->semanticBlockers)
                           << ",\"primitive_serialized_status\":"
                           << JsonString(PrimitiveAuthoringStatusName(
                                  asset->primitiveSerializedStatus))
                           << ",\"primitive_semantic_blockers\":"
                           << static_cast<std::uint32_t>(
                                  asset->primitiveSemanticBlockers)
                           << ",\"primitive_kind\":";
                    if (asset->soleOwnerPrimitiveKind) {
                        output << JsonString(PrimitiveKindName(
                            *asset->soleOwnerPrimitiveKind));
                    } else {
                        output << "null";
                    }
                    output << ",\"owners\":[";
                    for (std::size_t ownerIndex = 0u;
                         ownerIndex < asset->owners.size(); ++ownerIndex) {
                        if (ownerIndex != 0u) output << ',';
                        const auto& owner = asset->owners[ownerIndex];
                        output << "{\"owner_block\":"
                               << owner.ownerBlockIndex
                               << ",\"chain_status\":"
                               << JsonString(ChainStatusName(owner.chainStatus))
                               << ",\"has_chain\":"
                               << (owner.hasChain ? "true" : "false")
                               << ",\"semantic_blockers\":"
                               << static_cast<std::uint32_t>(
                                      owner.semanticBlockers)
                               << ",\"primitive_chain_status\":"
                               << JsonString(ChainStatusName(
                                      owner.primitiveChainStatus))
                               << ",\"primitive_serialized_status\":"
                               << JsonString(PrimitiveAuthoringStatusName(
                                      owner.primitiveSerializedStatus))
                               << ",\"has_primitive_chain\":"
                               << (owner.hasPrimitiveChain ? "true" : "false")
                               << ",\"primitive_semantic_blockers\":"
                               << static_cast<std::uint32_t>(
                                      owner.primitiveSemanticBlockers)
                               << ",\"primitive_kind\":";
                        if (owner.primitiveKind) {
                            output << JsonString(PrimitiveKindName(
                                *owner.primitiveKind));
                        } else {
                            output << "null";
                        }
                        output << ",\"primitive_error\":"
                               << JsonString(owner.primitiveError)
                               << ",\"error\":"
                               << JsonString(owner.error) << '}';
                    }
                    output << ']'
                           << ",\"triangle_count\":"
                           << asset->triangles.size();
                }
                output << '}';
            }
            output << "]}\n";
        }
        std::string error;
        if (storage.Failed() || !output) {
            throw std::runtime_error(
                "private reference manifest exceeds bounded serializer limit");
        }
        if (!ogc::WriteAtomicPrivateFile(path, storage.View(), error)) {
            throw std::runtime_error(error);
        }
    }

    void WritePrivateReferencePlacementManifest(
        const std::filesystem::path& path,
        std::string_view serialized)
    {
        std::string error;
        if (!ogc::WriteAtomicPrivateFile(path, serialized, error)) {
            throw std::runtime_error(error);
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
        if (arguments.help) {
            std::cout << HelpText();
            return EXIT_SUCCESS;
        }
        if (arguments.version) {
            std::cout << "OfflineGrassCore " OGC_VERSION << '\n';
            return EXIT_SUCCESS;
        }
        if (!ogc::ValidatePrivateOutputPaths(
                arguments.privateManifest,
                arguments.privateReferenceManifest,
                arguments.privateReferencePlacementManifest,
                error)) {
            std::cerr << "private manifest output validation failed: "
                      << error << '\n';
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
        if (arguments.catalogOnly) {
            const auto& counts = catalog.catalog.Counters();
            std::cout << "{\"diagnostic_schema\":3,\"event\":\"collision-asset-catalog\""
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
                      << ",\"primitive_shape_owners\":"
                      << counts.primitiveShapeOwners
                      << ",\"primitive_serialized_ready_owners\":"
                      << counts.primitiveSerializedReadyOwners
                      << ",\"primitive_box_owners\":"
                      << counts.primitiveBoxOwners
                      << ",\"primitive_sphere_owners\":"
                      << counts.primitiveSphereOwners
                      << ",\"primitive_capsule_owners\":"
                      << counts.primitiveCapsuleOwners
                      << ",\"primitive_convex_vertices_owners\":"
                      << counts.primitiveConvexVerticesOwners
                      << ",\"primitive_unsupported_shape_owners\":"
                      << counts.primitiveUnsupportedShapeOwners
                      << ",\"catalog_owned_bytes\":"
                      << catalog.catalog.Storage().estimatedOwnedBytes << "}\n";
            return EXIT_SUCCESS;
        }
        if (arguments.nestedCapsulePlacementDiagnostic) {
            const auto nested =
                ogc::BuildNifNestedCapsulePlacementDiagnostic(catalog.catalog);
            if (!nested) {
                std::cerr << "nested capsule placement diagnostic failed: "
                          << nested.error << '\n';
                return EXIT_FAILURE;
            }
            const auto& counts = nested.index.Counters();
            const auto& storage = nested.index.Storage();
            std::cout
                << "{\"diagnostic_schema\":11,\"event\":\"nif-nested-capsule-placement-diagnostic\""
                << ",\"contract\":"
                << JsonString(
                       ogc::kNifNestedCapsulePlacementDiagnosticContract)
                << ",\"assets\":" << counts.assets
                << ",\"ready\":" << counts.ready
                << ",\"ready_with_semantic_blockers\":"
                << counts.readyWithSemanticBlockers
                << ",\"refused\":" << counts.refused
                << ",\"asset_unavailable\":" << counts.assetUnavailable
                << ",\"owner_count_mismatch\":" << counts.ownerCountMismatch
                << ",\"owner_chain_not_ready\":" << counts.ownerChainNotReady
                << ",\"primitive_chain_not_ready\":"
                << counts.primitiveChainNotReady
                << ",\"primitive_shape_unsupported\":"
                << counts.primitiveShapeUnsupported
                << ",\"owner_path_unavailable\":"
                << counts.ownerPathUnavailable
                << ",\"owner_path_malformed\":" << counts.ownerPathMalformed
                << ",\"non_nested_path\":" << counts.nonNestedPath
                << ",\"unsupported_path_transform\":"
                << counts.unsupportedPathTransform
                << ",\"shared_composition_failure\":"
                << counts.sharedCompositionFailure
                << ",\"unsupported_composed_rotation\":"
                << counts.unsupportedComposedRotation
                << ",\"invalid_block_identity\":"
                << counts.invalidBlockIdentity
                << ",\"target_owner_mismatch\":"
                << counts.targetOwnerMismatch
                << ",\"capsule_target_null\":"
                << counts.capsuleTargetNull
                << ",\"capsule_target_owner\":"
                << counts.capsuleTargetOwner
                << ",\"capsule_target_other_reachable_av_object\":"
                << counts.capsuleTargetOtherReachableAvObject
                << ",\"capsule_target_other_av_object\":"
                << counts.capsuleTargetOtherAvObject
                << ",\"invalid_capsule\":" << counts.invalidCapsule
                << ",\"invalid_rigid_translation\":"
                << counts.invalidRigidTranslation
                << ",\"placement_refused\":" << counts.placementRefused
                << ",\"combined_semantic_blocker_mask\":"
                << static_cast<std::uint32_t>(
                       counts.combinedSemanticBlockerMask)
                << ",\"owned_bytes\":" << storage.estimatedOwnedBytes
                << "}\n";
            return EXIT_SUCCESS;
        }
        const auto capsulePlacementDiagnostic =
            ogc::BuildNifNativeCapsulePlacementDiagnostic(catalog.catalog);
        if (!capsulePlacementDiagnostic) {
            std::cerr << "native capsule placement diagnostic failed: "
                      << capsulePlacementDiagnostic.error << '\n';
            return EXIT_FAILURE;
        }
        const auto enableState = ogc::EnableStateAuthoringGraph::Create(
            references.value,
            winningIndex.value);
        if (!enableState) {
            std::cerr << "enable-state authoring graph failed: "
                      << enableState.error << '\n';
            return EXIT_FAILURE;
        }
        const auto physicalReferences = ogc::PhysicalReferenceIndex::Create(
            pluginViews,
            indexes,
            resolver.value,
            winningIndex.value,
            references.value,
            &enableState.value);
        if (!physicalReferences) {
            std::cerr << "physical-reference index failed: "
                      << physicalReferences.error << '\n';
            return EXIT_FAILURE;
        }
        auto authoringLimits = ogc::CollisionAuthoringInventoryLimits{};
        authoringLimits.retainPhysicalPlacementBits =
            arguments.privateReferencePlacementManifest.has_value() ||
            arguments.cellSceneCensus;
        authoringLimits.demandNormalizedDirectSlices =
            arguments.cellSceneCensus;
        const auto authoring = ogc::BuildCollisionAuthoringInventory(
            physicalReferences.value,
            catalog.catalog,
            authoringLimits);
        if (!authoring) {
            std::cerr << "collision authoring inventory failed: "
                      << authoring.error << '\n';
            return EXIT_FAILURE;
        }
        std::optional<ogc::NifCollisionOwnerAttachmentIndex> ownerAttachment;
        std::optional<std::string> placementJson;
        CellSceneCensus cellSceneCensus;
        if (arguments.privateManifest ||
            arguments.privateReferencePlacementManifest ||
            arguments.cellSceneCensus) {
            auto attachmentLimits = ogc::NifCollisionOwnerAttachmentLimits{};
            attachmentLimits.retainAssetContentProvenance =
                arguments.privateReferencePlacementManifest.has_value() ||
                arguments.cellSceneCensus;
            const auto attachmentResult =
                ogc::BuildNifCollisionOwnerAttachmentIndex(
                    authoring.inventory, catalog.catalog, attachmentLimits);
            if (!attachmentResult) {
                std::cerr << "normalized owner-space attachment failed at asset "
                          << attachmentResult.assetIndex << ": "
                          << attachmentResult.error << '\n';
                return EXIT_FAILURE;
            }
            ownerAttachment.emplace(std::move(attachmentResult.index));
            if (arguments.cellSceneCensus) {
                for (std::size_t cellIndex = 0u;
                     cellIndex < authoring.inventory.Cells().size(); ++cellIndex) {
                    if (authoring.inventory.ReferencesForCell(cellIndex).empty())
                        continue;
                    ++cellSceneCensus.examinedCells;
                    const auto scene = ogc::BuildNifCollisionDirectCellScene(
                        cellIndex,
                        physicalReferences.value,
                        authoring.inventory,
                        *ownerAttachment,
                        winningIndex.value);
                    if (scene) {
                        if (scene.counters.directCandidates == 0u) {
                            ++cellSceneCensus.readyExcludedOnlyCells;
                        } else {
                            ++cellSceneCensus.readyCandidateCells;
                        }
                        cellSceneCensus.readyReferences +=
                            scene.counters.normalizedReferences;
                        cellSceneCensus.triangles += scene.counters.triangles;
                        if (ogc::HasPhysicalReferenceBlocker(
                                scene.unresolvedPhysicalBlockers,
                                ogc::PhysicalReferenceBlocker::
                                    largeReferenceMergeUnknown)) {
                            ++cellSceneCensus.nativeMergeUnknownCells;
                        }
                        continue;
                    }
                    switch (scene.status) {
                    case ogc::NifCollisionCellSceneStatus::invalidInput:
                        std::cerr << "direct cell scene census invariant failed at cell "
                                  << cellIndex << ": " << scene.error << '\n';
                        return EXIT_FAILURE;
                    case ogc::NifCollisionCellSceneStatus::unsupportedCellIdentity:
                        ++cellSceneCensus.unsupportedCellIdentity;
                        break;
                    case ogc::NifCollisionCellSceneStatus::incompleteDirectReferences:
                        ++cellSceneCensus.incompleteDirectReferences;
                        switch (scene.referenceStatus) {
                        case ogc::NifCollisionReferencePlacementStatus::
                            physicalBlocked:
                            ++cellSceneCensus.incompletePhysicalBlocked;
                            break;
                        case ogc::NifCollisionReferencePlacementStatus::
                            assetUnavailable:
                            ++cellSceneCensus.incompleteAssetUnavailable;
                            break;
                        case ogc::NifCollisionReferencePlacementStatus::
                            ownerUnavailable:
                            ++cellSceneCensus.incompleteOwnerUnavailable;
                            if (const auto* asset =
                                    authoring.inventory.Asset(scene.assetIndex);
                                asset != nullptr &&
                                asset->primitiveSerializedStatus ==
                                    ogc::CollisionAuthoringPrimitiveStatus::
                                        serializedReady) {
                                ++cellSceneCensus.incompleteOwnerPrimitiveReady;
                                if (!asset->soleOwnerPrimitiveKind) {
                                    ++cellSceneCensus.
                                        incompleteOwnerPrimitiveUnknownKind;
                                } else {
                                    switch (*asset->soleOwnerPrimitiveKind) {
                                    case ogc::NifPrimitiveShapeKind::box:
                                        ++cellSceneCensus.
                                            incompleteOwnerPrimitiveBox;
                                        break;
                                    case ogc::NifPrimitiveShapeKind::sphere:
                                        ++cellSceneCensus.
                                            incompleteOwnerPrimitiveSphere;
                                        break;
                                    case ogc::NifPrimitiveShapeKind::capsule:
                                        ++cellSceneCensus.
                                            incompleteOwnerPrimitiveCapsule;
                                        break;
                                    case ogc::NifPrimitiveShapeKind::
                                        convexVertices:
                                        ++cellSceneCensus.
                                            incompleteOwnerPrimitiveConvexVertices;
                                        break;
                                    }
                                }
                            } else {
                                ++cellSceneCensus.
                                    incompleteOwnerPrimitiveNotReady;
                            }
                            break;
                        default:
                            ++cellSceneCensus.incompletePlacementFailure;
                            break;
                        }
                        break;
                    case ogc::NifCollisionCellSceneStatus::unsupportedCollisionLayer:
                        ++cellSceneCensus.unsupportedCollisionLayer;
                        break;
                    case ogc::NifCollisionCellSceneStatus::resourceLimit:
                        ++cellSceneCensus.resourceLimit;
                        break;
                    case ogc::NifCollisionCellSceneStatus::allocationFailure:
                        ++cellSceneCensus.allocationFailure;
                        break;
                    case ogc::NifCollisionCellSceneStatus::
                        normalizedDirectSliceReady:
                        break;
                    }
                }
            }
            if (arguments.privateReferencePlacementManifest) {
                const auto placement =
                    ogc::BuildNifCollisionReferencePlacementIndex(
                        physicalReferences.value,
                        authoring.inventory,
                        *ownerAttachment);
                if (!placement) {
                    std::cerr << "normalized reference placement failed at cell "
                              << placement.cellIndex << ", reference "
                              << placement.referenceIndex << ": "
                              << placement.error << '\n';
                    return EXIT_FAILURE;
                }
                const auto serialized =
                    ogc::SerializeNifCollisionReferencePlacementJsonl(
                        placement.index);
                if (!serialized) {
                    throw std::runtime_error(
                        serialized.error.empty() ?
                            "private reference placement manifest serialization failed" :
                            serialized.error);
                }
                placementJson.emplace(serialized.jsonl);
            }
            if (arguments.privateManifest) {
                WritePrivateManifest(
                    *arguments.privateManifest,
                    catalog.catalog,
                    winningIndex.value,
                    *ownerAttachment);
            }
        }
        if (arguments.privateReferenceManifest) {
            WritePrivateReferenceManifest(
                *arguments.privateReferenceManifest,
                authoring.inventory);
        }
        if (arguments.privateReferencePlacementManifest) {
            if (!placementJson)
                throw std::runtime_error(
                    "private reference placement serialization was not prepared");
            WritePrivateReferencePlacementManifest(
                *arguments.privateReferencePlacementManifest,
                *placementJson);
        }

        const auto& counts = catalog.catalog.Counters();
        const auto& authoringCounts = authoring.inventory.Counters();
        const auto& capsulePlacementCounts =
            capsulePlacementDiagnostic.index.Counters();
        const auto& capsulePlacementStorage =
            capsulePlacementDiagnostic.index.Storage();
        std::cout << "{\"diagnostic_schema\":10,\"event\":\"collision-asset-selection\""
                  << ",\"cmsd_transform_convention\":"
                  << JsonString(ogc::kNormalizedNifCompressedMeshTransform)
                  << ",\"reference_body_identity_contract\":"
                  << JsonString(
                         ogc::kNormalizedReferenceBodyIdentityContract)
                  << ",\"cell_scene_census_requested\":"
                  << (arguments.cellSceneCensus ? "true" : "false")
                  << ",\"direct_slice_examined_cells\":"
                  << cellSceneCensus.examinedCells
                  << ",\"direct_slice_ready_candidate_cells\":"
                  << cellSceneCensus.readyCandidateCells
                  << ",\"direct_slice_ready_excluded_only_cells\":"
                  << cellSceneCensus.readyExcludedOnlyCells
                  << ",\"direct_slice_ready_references\":"
                  << cellSceneCensus.readyReferences
                  << ",\"direct_slice_triangles\":"
                  << cellSceneCensus.triangles
                  << ",\"direct_slice_native_complete_cells\":0"
                  << ",\"direct_slice_native_merge_unknown_cells\":"
                  << cellSceneCensus.nativeMergeUnknownCells
                  << ",\"direct_slice_unsupported_identity_cells\":"
                  << cellSceneCensus.unsupportedCellIdentity
                  << ",\"direct_slice_incomplete_cells\":"
                  << cellSceneCensus.incompleteDirectReferences
                  << ",\"direct_slice_incomplete_physical_blocked_cells\":"
                  << cellSceneCensus.incompletePhysicalBlocked
                  << ",\"direct_slice_incomplete_asset_unavailable_cells\":"
                  << cellSceneCensus.incompleteAssetUnavailable
                  << ",\"direct_slice_incomplete_owner_unavailable_cells\":"
                  << cellSceneCensus.incompleteOwnerUnavailable
                  << ",\"direct_slice_incomplete_owner_primitive_ready_cells\":"
                  << cellSceneCensus.incompleteOwnerPrimitiveReady
                  << ",\"direct_slice_incomplete_owner_primitive_box_cells\":"
                  << cellSceneCensus.incompleteOwnerPrimitiveBox
                  << ",\"direct_slice_incomplete_owner_primitive_sphere_cells\":"
                  << cellSceneCensus.incompleteOwnerPrimitiveSphere
                  << ",\"direct_slice_incomplete_owner_primitive_capsule_cells\":"
                  << cellSceneCensus.incompleteOwnerPrimitiveCapsule
                  << ",\"direct_slice_incomplete_owner_primitive_convex_vertices_cells\":"
                  << cellSceneCensus.incompleteOwnerPrimitiveConvexVertices
                  << ",\"direct_slice_incomplete_owner_primitive_unknown_kind_cells\":"
                  << cellSceneCensus.incompleteOwnerPrimitiveUnknownKind
                  << ",\"direct_slice_incomplete_owner_primitive_not_ready_cells\":"
                  << cellSceneCensus.incompleteOwnerPrimitiveNotReady
                  << ",\"direct_slice_incomplete_placement_failure_cells\":"
                  << cellSceneCensus.incompletePlacementFailure
                  << ",\"direct_slice_unsupported_layer_cells\":"
                  << cellSceneCensus.unsupportedCollisionLayer
                  << ",\"direct_slice_resource_limited_cells\":"
                  << cellSceneCensus.resourceLimit
                  << ",\"direct_slice_allocation_failure_cells\":"
                  << cellSceneCensus.allocationFailure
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
                  << ",\"primitive_shape_owners\":"
                  << counts.primitiveShapeOwners
                  << ",\"primitive_serialized_ready_owners\":"
                  << counts.primitiveSerializedReadyOwners
                  << ",\"primitive_box_owners\":"
                  << counts.primitiveBoxOwners
                  << ",\"primitive_sphere_owners\":"
                  << counts.primitiveSphereOwners
                  << ",\"primitive_capsule_owners\":"
                  << counts.primitiveCapsuleOwners
                  << ",\"primitive_convex_vertices_owners\":"
                  << counts.primitiveConvexVerticesOwners
                  << ",\"primitive_unsupported_shape_owners\":"
                  << counts.primitiveUnsupportedShapeOwners
                  << ",\"catalog_owned_bytes\":"
                  << catalog.catalog.Storage().estimatedOwnedBytes
                  << ",\"authoring_assets\":" << authoringCounts.assets
                  << ",\"authoring_assets_ready\":"
                  << authoringCounts.assetsReady
                  << ",\"authoring_assets_catalog_unavailable\":"
                  << authoringCounts.assetsCatalogUnavailable
                  << ",\"authoring_assets_zero_owners\":"
                  << authoringCounts.assetsZeroOwners
                  << ",\"authoring_assets_multiple_owners\":"
                  << authoringCounts.assetsMultipleOwners
                  << ",\"authoring_assets_owner_not_ready\":"
                  << authoringCounts.assetsOwnerNotReady
                  << ",\"authoring_assets_geometry_failed\":"
                  << authoringCounts.assetsGeometryFailed
                  << ",\"authoring_assets_unsupported_transforms\":"
                  << authoringCounts.assetsUnsupportedTransforms
                  << ",\"authoring_assets_unsupported_references\":"
                  << authoringCounts.assetsUnsupportedReferences
                  << ",\"authoring_assets_malformed_geometry\":"
                  << authoringCounts.assetsMalformedGeometry
                  << ",\"authoring_assets_invalid_geometry_indices\":"
                  << authoringCounts.assetsInvalidGeometryIndices
                  << ",\"authoring_assets_non_finite_geometry\":"
                  << authoringCounts.assetsNonFiniteGeometry
                  << ",\"authoring_assets_degenerate_geometry\":"
                  << authoringCounts.assetsDegenerateGeometry
                  << ",\"authoring_assets_geometry_arithmetic_overflows\":"
                  << authoringCounts.assetsGeometryArithmeticOverflows
                  << ",\"authoring_assets_geometry_demanded\":"
                  << authoringCounts.assetsGeometryDemanded
                  << ",\"authoring_assets_geometry_decode_attempted\":"
                  << authoringCounts.assetsGeometryDecodeAttempted
                  << ",\"authoring_assets_geometry_decode_skipped_not_demanded\":"
                  << authoringCounts.assetsGeometryDecodeSkippedNotDemanded
                  << ",\"authoring_requested_input_elements\":"
                  << authoringCounts.requestedInputElements
                  << ",\"authoring_requested_input_bytes\":"
                  << authoringCounts.requestedInputBytes
                  << ",\"primitive_serialized_assets_ready\":"
                  << authoringCounts.assetsPrimitiveSerializedReady
                  << ",\"primitive_serialized_assets_catalog_unavailable\":"
                  << authoringCounts.assetsPrimitiveCatalogUnavailable
                  << ",\"primitive_serialized_assets_zero_owners\":"
                  << authoringCounts.assetsPrimitiveZeroOwners
                  << ",\"primitive_serialized_assets_multiple_owners\":"
                  << authoringCounts.assetsPrimitiveMultipleOwners
                  << ",\"primitive_serialized_assets_owner_not_ready\":"
                  << authoringCounts.assetsPrimitiveOwnerNotReady
                  << ",\"primitive_serialized_assets_box\":"
                  << authoringCounts.assetsPrimitiveBox
                  << ",\"primitive_serialized_assets_sphere\":"
                  << authoringCounts.assetsPrimitiveSphere
                  << ",\"primitive_serialized_assets_capsule\":"
                  << authoringCounts.assetsPrimitiveCapsule
                  << ",\"primitive_serialized_assets_convex_vertices\":"
                  << authoringCounts.assetsPrimitiveConvexVertices
                  << ",\"authoring_cells\":" << authoringCounts.cells
                  << ",\"authoring_references\":"
                  << authoringCounts.references
                  << ",\"authoring_direct_cell_candidates\":"
                  << authoringCounts.directCellCandidates
                  << ",\"authoring_blocked_cells\":"
                  << authoringCounts.blockedCells
                  << ",\"authoring_unsupported_actors\":"
                  << authoringCounts.unsupportedActors
                  << ",\"authoring_persistent_attachments_unknown\":"
                  << authoringCounts.persistentAttachmentsUnknown
                  << ",\"authoring_visible_distant_attachments_unknown\":"
                  << authoringCounts.visibleDistantAttachmentsUnknown
                  << ",\"authoring_unsupported_groups\":"
                  << authoringCounts.unsupportedGroups
                  << ",\"authoring_missing_asset_bindings\":"
                  << authoringCounts.referencesMissingAssetBinding
                  << ",\"authoring_unavailable_assets\":"
                  << authoringCounts.referencesUnavailableAsset
                  << ",\"authoring_ambiguous_assets\":"
                  << authoringCounts.referencesAmbiguousAsset
                  << ",\"primitive_serialized_references_ready\":"
                  << authoringCounts.referencesPrimitiveSerializedReady
                  << ",\"primitive_serialized_references_catalog_unavailable\":"
                  << authoringCounts.referencesPrimitiveCatalogUnavailable
                  << ",\"primitive_serialized_references_zero_owners\":"
                  << authoringCounts.referencesPrimitiveZeroOwners
                  << ",\"primitive_serialized_references_multiple_owners\":"
                  << authoringCounts.referencesPrimitiveMultipleOwners
                  << ",\"primitive_serialized_references_owner_not_ready\":"
                  << authoringCounts.referencesPrimitiveOwnerNotReady
                  << ",\"primitive_serialized_references_missing_asset_bindings\":"
                  << authoringCounts.referencesPrimitiveMissingAssetBinding
                  << ",\"primitive_serialized_references_box\":"
                  << authoringCounts.referencesPrimitiveBox
                  << ",\"primitive_serialized_references_sphere\":"
                  << authoringCounts.referencesPrimitiveSphere
                  << ",\"primitive_serialized_references_capsule\":"
                  << authoringCounts.referencesPrimitiveCapsule
                  << ",\"primitive_serialized_references_convex_vertices\":"
                  << authoringCounts.referencesPrimitiveConvexVertices
                  << ",\"authoring_triangles\":"
                  << authoringCounts.triangles
                  << ",\"authoring_input_elements\":"
                  << authoringCounts.inputElements
                  << ",\"authoring_input_bytes\":"
                  << authoringCounts.inputBytes
                  << ",\"authoring_owned_bytes\":"
                  << authoring.inventory.Storage().estimatedOwnedBytes
                  << ",\"bounded_capsule_placement_candidate_assets\":"
                  << capsulePlacementCounts.assets
                  << ",\"bounded_capsule_placement_candidate_ready\":"
                  << capsulePlacementCounts.ready
                  << ",\"bounded_capsule_placement_candidate_refused\":"
                  << capsulePlacementCounts.refused
                  << ",\"bounded_capsule_placement_candidate_asset_unavailable\":"
                  << capsulePlacementCounts.assetUnavailable
                  << ",\"bounded_capsule_placement_candidate_owner_count_mismatch\":"
                  << capsulePlacementCounts.ownerCountMismatch
                  << ",\"bounded_capsule_placement_candidate_owner_chain_not_ready\":"
                  << capsulePlacementCounts.ownerChainNotReady
                  << ",\"bounded_capsule_placement_candidate_primitive_chain_not_ready\":"
                  << capsulePlacementCounts.primitiveChainNotReady
                  << ",\"bounded_capsule_placement_candidate_primitive_shape_unsupported\":"
                  << capsulePlacementCounts.primitiveShapeUnsupported
                  << ",\"bounded_capsule_placement_candidate_owner_path_unavailable\":"
                  << capsulePlacementCounts.ownerPathUnavailable
                  << ",\"bounded_capsule_placement_candidate_owner_path_malformed\":"
                  << capsulePlacementCounts.ownerPathMalformed
                  << ",\"bounded_capsule_placement_candidate_unsupported_ancestor_transform\":"
                  << capsulePlacementCounts.unsupportedAncestorTransform
                  << ",\"bounded_capsule_placement_candidate_unsupported_owner_rotation\":"
                  << capsulePlacementCounts.unsupportedOwnerRotation
                  << ",\"bounded_capsule_placement_candidate_invalid_block_identity\":"
                  << capsulePlacementCounts.invalidBlockIdentity
                  << ",\"bounded_capsule_placement_candidate_target_owner_mismatch\":"
                  << capsulePlacementCounts.targetOwnerMismatch
                  << ",\"bounded_capsule_placement_candidate_capsule_target_null\":"
                  << capsulePlacementCounts.capsuleTargetNull
                  << ",\"bounded_capsule_placement_candidate_capsule_target_owner\":"
                  << capsulePlacementCounts.capsuleTargetOwner
                  << ",\"bounded_capsule_placement_candidate_capsule_target_other_reachable_av_object\":"
                  << capsulePlacementCounts.capsuleTargetOtherReachableAvObject
                  << ",\"bounded_capsule_placement_candidate_capsule_target_other_av_object\":"
                  << capsulePlacementCounts.capsuleTargetOtherAvObject
                  << ",\"bounded_capsule_placement_candidate_invalid_capsule\":"
                  << capsulePlacementCounts.invalidCapsule
                  << ",\"bounded_capsule_placement_candidate_invalid_rigid_translation\":"
                  << capsulePlacementCounts.invalidRigidTranslation
                  << ",\"bounded_capsule_placement_candidate_placement_refused\":"
                  << capsulePlacementCounts.placementRefused
                  << ",\"bounded_capsule_placement_candidate_ready_with_semantic_blockers\":"
                  << capsulePlacementCounts.readyWithSemanticBlockers
                  << ",\"bounded_capsule_placement_candidate_combined_semantic_blocker_mask\":"
                  << static_cast<std::uint32_t>(
                         capsulePlacementCounts.combinedSemanticBlockerMask)
                  << ",\"bounded_capsule_placement_candidate_owned_bytes\":"
                  << capsulePlacementStorage.estimatedOwnedBytes << "}\n";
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
