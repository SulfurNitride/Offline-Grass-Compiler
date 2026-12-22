#include "ogc/cgid/GrassGeometryCatalog.h"
#include "ogc/nif/NifGeometry.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
    constexpr std::string_view kHeader =
        "Gamebryo File Format, Version 20.2.0.7\n";
    constexpr std::uint32_t kNoReference = 0xFFFFFFFFu;

    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    template <class T>
    void AppendLittle(std::vector<std::byte>& bytes, T value)
    {
        for (std::size_t index = 0; index < sizeof(T); ++index) {
            bytes.push_back(static_cast<std::byte>(
                (static_cast<std::uint64_t>(value) >> (index * 8u)) & 0xFFu));
        }
    }

    void AppendBytes(std::vector<std::byte>& bytes, std::size_t count)
    {
        bytes.insert(bytes.end(), count, std::byte{});
    }

    void AppendText(std::vector<std::byte>& bytes, std::string_view text)
    {
        for (const auto character : text) {
            bytes.push_back(static_cast<std::byte>(
                static_cast<unsigned char>(character)));
        }
    }

    void AppendSizedText(std::vector<std::byte>& bytes, std::string_view text)
    {
        AppendLittle<std::uint32_t>(
            bytes,
            static_cast<std::uint32_t>(text.size()));
        AppendText(bytes, text);
    }

    void SetLittle32(
        std::vector<std::byte>& bytes,
        std::size_t offset,
        std::uint32_t value)
    {
        Require(offset + 4u <= bytes.size(), "mutation offset in fixture");
        for (std::size_t index = 0; index < 4u; ++index) {
            bytes[offset + index] = static_cast<std::byte>(
                (value >> (index * 8u)) & 0xFFu);
        }
    }

    struct SyntheticBlock
    {
        std::string type;
        std::vector<std::byte> bytes;
    };

    struct SyntheticNif
    {
        std::vector<std::byte> bytes;
        std::vector<std::size_t> blockOffsets;
    };

    std::vector<std::byte> BuildRoot(
        std::span<const std::uint32_t> children,
        std::uint32_t nameIndex = 0u,
        std::span<const std::uint32_t> extraReferences = {})
    {
        std::vector<std::byte> bytes;
        AppendLittle(bytes, nameIndex);
        AppendLittle<std::uint32_t>(
            bytes,
            static_cast<std::uint32_t>(extraReferences.size()));
        for (const auto reference : extraReferences) {
            AppendLittle(bytes, reference);
        }
        AppendLittle(bytes, kNoReference);
        AppendBytes(bytes, 56u);
        AppendLittle(bytes, kNoReference);
        AppendLittle<std::uint32_t>(
            bytes,
            static_cast<std::uint32_t>(children.size()));
        for (const auto child : children) {
            AppendLittle(bytes, child);
        }
        AppendLittle<std::uint32_t>(bytes, 0u);
        return bytes;
    }

    std::vector<std::byte> BuildShape(
        std::string_view type,
        std::uint16_t triangles,
        std::uint16_t vertices,
        std::span<const std::uint32_t> extraReferences = {})
    {
        std::vector<std::byte> bytes;
        AppendLittle(bytes, kNoReference);
        AppendLittle<std::uint32_t>(
            bytes,
            static_cast<std::uint32_t>(extraReferences.size()));
        for (const auto reference : extraReferences) {
            AppendLittle(bytes, reference);
        }
        AppendLittle(bytes, kNoReference);
        AppendBytes(bytes, 56u);
        AppendLittle(bytes, kNoReference);
        AppendBytes(bytes, 16u);
        AppendLittle(bytes, kNoReference);
        AppendLittle(bytes, kNoReference);
        AppendLittle(bytes, kNoReference);

        constexpr std::uint64_t vertexDescription =
            (std::uint64_t{ 1u } << 44u) | 4u;
        AppendLittle(bytes, vertexDescription);
        AppendLittle(bytes, triangles);
        AppendLittle(bytes, vertices);
        const auto dataSize =
            static_cast<std::uint32_t>(vertices) * 16u +
            static_cast<std::uint32_t>(triangles) * 6u;
        AppendLittle(bytes, dataSize);
        AppendBytes(bytes, dataSize);
        AppendLittle<std::uint32_t>(bytes, 0u);

        if (type == "BSSubIndexTriShape") {
            AppendLittle<std::uint32_t>(bytes, 0u);
        }
        else if (type == "BSMeshLODTriShape") {
            AppendBytes(bytes, 12u);
        }
        else if (type == "BSDynamicTriShape") {
            const auto dynamicSize = static_cast<std::uint32_t>(vertices) * 16u;
            AppendLittle(bytes, dynamicSize);
            AppendBytes(bytes, dynamicSize);
        }
        return bytes;
    }

    SyntheticNif BuildNif(
        std::vector<SyntheticBlock> blocks,
        std::uint32_t streamVersion = 100u)
    {
        SyntheticNif result;
        AppendText(result.bytes, kHeader);
        AppendLittle<std::uint32_t>(result.bytes, 0x14020007u);
        AppendLittle<std::uint8_t>(result.bytes, 1u);
        AppendLittle<std::uint32_t>(result.bytes, 12u);
        AppendLittle<std::uint32_t>(
            result.bytes,
            static_cast<std::uint32_t>(blocks.size()));
        AppendLittle<std::uint32_t>(result.bytes, streamVersion);
        for (std::size_t index = 0; index < 3u; ++index) {
            AppendLittle<std::uint8_t>(result.bytes, 1u);
            AppendLittle<std::uint8_t>(result.bytes, 0u);
        }

        std::vector<std::string> types;
        std::map<std::string, std::uint16_t> typeIndices;
        std::vector<std::uint16_t> blockTypeIndices;
        for (const auto& block : blocks) {
            const auto found = typeIndices.find(block.type);
            if (found != typeIndices.end()) {
                blockTypeIndices.push_back(found->second);
                continue;
            }
            const auto index = static_cast<std::uint16_t>(types.size());
            types.push_back(block.type);
            typeIndices.emplace(block.type, index);
            blockTypeIndices.push_back(index);
        }
        AppendLittle<std::uint16_t>(
            result.bytes,
            static_cast<std::uint16_t>(types.size()));
        for (const auto& type : types) {
            AppendSizedText(result.bytes, type);
        }
        for (const auto typeIndex : blockTypeIndices) {
            AppendLittle(result.bytes, typeIndex);
        }
        for (const auto& block : blocks) {
            AppendLittle<std::uint32_t>(
                result.bytes,
                static_cast<std::uint32_t>(block.bytes.size()));
        }

        AppendLittle<std::uint32_t>(result.bytes, 1u);
        AppendLittle<std::uint32_t>(result.bytes, 10u);
        AppendSizedText(result.bytes, "Scene Root");
        AppendLittle<std::uint32_t>(result.bytes, 0u);

        for (const auto& block : blocks) {
            result.blockOffsets.push_back(result.bytes.size());
            result.bytes.insert(
                result.bytes.end(),
                block.bytes.begin(),
                block.bytes.end());
        }
        AppendLittle<std::uint32_t>(result.bytes, 1u);
        AppendLittle<std::uint32_t>(result.bytes, 0u);
        return result;
    }

    SyntheticNif BuildBasic(
        std::string type = "BSTriShape",
        std::uint16_t triangles = 54u,
        std::uint16_t vertices = 47u)
    {
        const std::array children{ std::uint32_t{ 1u } };
        return BuildNif({
            { "NiNode", BuildRoot(children) },
            { type, BuildShape(type, triangles, vertices) },
        });
    }

    void TestExactMetadata()
    {
        const auto fixture = BuildBasic();
        const auto result = ogc::DecodeSseGrassNifGeometry(fixture.bytes);
        Require(static_cast<bool>(result), "decode canonical BSTriShape fixture");
        Require(
            result.metadata.triangleCount == 54u &&
                result.metadata.vertexCount == 47u &&
                result.metadata.childBlockIndex == 1u &&
                result.metadata.rootBlockType == "NiNode" &&
                result.metadata.blockType == "BSTriShape" &&
                result.error.empty(),
            "return exact grass geometry metadata");
    }

    void TestSupportedFamilyAndVariablePrefixes()
    {
        constexpr std::array types{
            std::string_view("BSTriShape"),
            std::string_view("BSSubIndexTriShape"),
            std::string_view("BSMeshLODTriShape"),
            std::string_view("BSDynamicTriShape"),
        };
        for (const auto type : types) {
            const std::array rootExtras{ kNoReference, std::uint32_t{ 1u } };
            const std::array shapeExtras{ kNoReference };
            const std::array children{ std::uint32_t{ 2u } };
            auto fixture = BuildNif({
                { "NiNode", BuildRoot(children, 0u, rootExtras) },
                { "UnknownBlock", { std::byte{ 0xA5 } } },
                { std::string(type), BuildShape(type, 7u, 9u, shapeExtras) },
            });
            const auto result = ogc::DecodeSseGrassNifGeometry(fixture.bytes);
            Require(static_cast<bool>(result), "decode supported shape family");
            Require(
                result.metadata.blockType == type &&
                    result.metadata.childBlockIndex == 2u &&
                    result.metadata.triangleCount == 7u &&
                    result.metadata.vertexCount == 9u,
                "shape family preserves type and nonadjacent child index");
        }
    }

    void TestExactFirstChildSelection()
    {
        const std::array children{ std::uint32_t{ 2u }, std::uint32_t{ 1u } };
        const auto fixture = BuildNif({
            { "NiNode", BuildRoot(children) },
            { "BSTriShape", BuildShape("BSTriShape", 54u, 47u) },
            { "BSTriShape", BuildShape("BSTriShape", 3u, 5u) },
        });
        const auto result = ogc::DecodeSseGrassNifGeometry(fixture.bytes);
        Require(
            result && result.metadata.childBlockIndex == 2u &&
                result.metadata.triangleCount == 3u &&
                result.metadata.vertexCount == 5u,
            "root child zero wins without graph search");

        const std::array unsupportedFirst{
            std::uint32_t{ 1u }, std::uint32_t{ 2u } };
        const auto noFallback = BuildNif({
            { "NiNode", BuildRoot(unsupportedFirst) },
            { "NiTriShape", { std::byte{} } },
            { "BSTriShape", BuildShape("BSTriShape", 54u, 47u) },
        });
        const auto unsupported = ogc::DecodeSseGrassNifGeometry(noFallback.bytes);
        Require(
            unsupported.status ==
                ogc::NifGeometryStatus::unsupportedGeometryType,
            "supported shape elsewhere does not replace child zero");
    }

    // Stream-83 (Skyrim LE) NiTriShape/BSLODTriShape with materials.
    std::vector<std::byte> BuildLegacyShape(
        std::string_view type,
        std::uint32_t dataIndex,
        std::uint32_t skinIndex = kNoReference)
    {
        std::vector<std::byte> bytes;
        AppendLittle(bytes, kNoReference);
        AppendLittle<std::uint32_t>(bytes, 0u);
        AppendLittle(bytes, kNoReference);
        AppendBytes(bytes, 56u);
        AppendLittle(bytes, kNoReference);
        AppendLittle(bytes, dataIndex);
        AppendLittle(bytes, skinIndex);
        AppendLittle<std::uint32_t>(bytes, 1u);
        AppendBytes(bytes, 8u);
        AppendLittle<std::uint32_t>(bytes, 0u);
        AppendLittle<std::uint8_t>(bytes, 0u);
        AppendLittle(bytes, kNoReference);
        AppendLittle(bytes, kNoReference);
        if (type == "BSLODTriShape") {
            AppendBytes(bytes, 12u);
        }
        return bytes;
    }

    std::vector<std::byte> BuildLegacyShapeData(
        std::uint16_t triangles,
        std::uint16_t vertices,
        std::uint16_t vectorFlags,
        bool colors,
        std::uint16_t matchGroups)
    {
        std::vector<std::byte> bytes;
        AppendLittle<std::uint32_t>(bytes, 0u);
        AppendLittle(bytes, vertices);
        AppendLittle<std::uint16_t>(bytes, 0u);
        AppendLittle<std::uint8_t>(bytes, 1u);
        AppendBytes(bytes, std::size_t{ vertices } * 12u);
        AppendLittle(bytes, vectorFlags);
        AppendLittle<std::uint32_t>(bytes, 0x15C7DEE3u);
        AppendLittle<std::uint8_t>(bytes, 1u);
        AppendBytes(bytes, std::size_t{ vertices } * 12u);
        if ((vectorFlags & 0x1000u) != 0u) {
            AppendBytes(bytes, std::size_t{ vertices } * 24u);
        }
        AppendBytes(bytes, 16u);
        AppendLittle<std::uint8_t>(bytes, colors ? 1u : 0u);
        if (colors) {
            AppendBytes(bytes, std::size_t{ vertices } * 16u);
        }
        if ((vectorFlags & 0x0001u) != 0u) {
            AppendBytes(bytes, std::size_t{ vertices } * 8u);
        }
        AppendLittle<std::uint16_t>(bytes, 0u);
        AppendLittle(bytes, kNoReference);
        AppendLittle(bytes, triangles);
        AppendLittle<std::uint32_t>(bytes, std::uint32_t{ triangles } * 3u);
        AppendLittle<std::uint8_t>(bytes, 1u);
        AppendBytes(bytes, std::size_t{ triangles } * 6u);
        AppendLittle(bytes, matchGroups);
        for (std::uint16_t group = 0; group < matchGroups; ++group) {
            AppendLittle<std::uint16_t>(bytes, 2u);
            AppendBytes(bytes, 4u);
        }
        return bytes;
    }

    void TestLegacyStreamGeometry()
    {
        const std::array children{ std::uint32_t{ 1u } };
        for (const std::string type : { "NiTriShape", "BSLODTriShape" }) {
            for (const std::uint16_t flags : { std::uint16_t{ 0x0001u },
                     std::uint16_t{ 0x1001u } }) {
                for (const bool colors : { false, true }) {
                    const auto fixture = BuildNif({
                        { "BSLeafAnimNode", BuildRoot(children) },
                        { type, BuildLegacyShape(type, 2u) },
                        { "NiTriShapeData",
                            BuildLegacyShapeData(62u, 92u, flags, colors, 1u) },
                    }, 83u);
                    const auto result =
                        ogc::DecodeSseGrassNifGeometry(fixture.bytes);
                    Require(
                        result && result.metadata.triangleCount == 62u &&
                            result.metadata.vertexCount == 92u &&
                            result.metadata.blockType == type &&
                            result.metadata.childBlockIndex == 1u,
                        "LE stream-83 shape data yields exact counts");
                }
            }
        }

        const auto skinned = BuildNif({
            { "BSFadeNode", BuildRoot(children) },
            { "NiTriShape", BuildLegacyShape("NiTriShape", 2u, 3u) },
            { "NiTriShapeData", BuildLegacyShapeData(8u, 16u, 1u, false, 0u) },
            { "NiSkinInstance", {} },
        }, 83u);
        Require(
            ogc::DecodeSseGrassNifGeometry(skinned.bytes).status ==
                ogc::NifGeometryStatus::unsupportedGeometryType,
            "skinned LE grass is rejected");

        auto trailing = BuildLegacyShapeData(8u, 16u, 1u, false, 0u);
        trailing.push_back(std::byte{});
        const auto malformed = BuildNif({
            { "BSFadeNode", BuildRoot(children) },
            { "NiTriShape", BuildLegacyShape("NiTriShape", 2u) },
            { "NiTriShapeData", trailing },
        }, 83u);
        Require(
            ogc::DecodeSseGrassNifGeometry(malformed.bytes).status ==
                ogc::NifGeometryStatus::malformedGeometry,
            "LE shape data must end exactly at its block size");

        const auto modernInLegacy = BuildNif({
            { "BSFadeNode", BuildRoot(children) },
            { "BSTriShape", BuildShape("BSTriShape", 54u, 47u) },
        }, 83u);
        Require(
            ogc::DecodeSseGrassNifGeometry(modernInLegacy.bytes).status ==
                ogc::NifGeometryStatus::unsupportedGeometryType,
            "stream 83 does not accept BSTriShape");

        const auto otherStream = BuildNif({
            { "BSFadeNode", BuildRoot(children) },
            { "BSTriShape", BuildShape("BSTriShape", 54u, 47u) },
        }, 130u);
        Require(
            ogc::DecodeSseGrassNifGeometry(otherStream.bytes).status ==
                ogc::NifGeometryStatus::unsupportedVersion,
            "other Bethesda streams remain unsupported");
    }

    void TestStockRootSubclassLayout()
    {
        const std::array children{ std::uint32_t{ 1u } };
        const auto fixture = BuildNif({
            { "BSFadeNode", BuildRoot(children) },
            { "BSTriShape", BuildShape("BSTriShape", 54u, 47u) },
        });
        const auto result = ogc::DecodeSseGrassNifGeometry(fixture.bytes);
        Require(
            result && result.metadata.rootBlockType == "BSFadeNode" &&
                result.metadata.triangleCount == 54u &&
                result.metadata.vertexCount == 47u,
            "serialization-identical stock BSFadeNode root is supported");
    }

    void TestExplicitStructuralFailures()
    {
        Require(
            ogc::DecodeSseGrassNifGeometry({}).status ==
                ogc::NifGeometryStatus::truncated,
            "empty input is explicitly truncated");

        auto badHeader = BuildBasic();
        badHeader.bytes[0] = std::byte{ 'X' };
        Require(
            ogc::DecodeSseGrassNifGeometry(badHeader.bytes).status ==
                ogc::NifGeometryStatus::invalidHeader,
            "wrong header is explicit");

        auto badVersion = BuildBasic();
        badVersion.bytes[kHeader.size()] = std::byte{};
        Require(
            ogc::DecodeSseGrassNifGeometry(badVersion.bytes).status ==
                ogc::NifGeometryStatus::unsupportedVersion,
            "wrong version is explicit");

        auto badEndian = BuildBasic();
        badEndian.bytes[kHeader.size() + 4u] = std::byte{};
        Require(
            ogc::DecodeSseGrassNifGeometry(badEndian.bytes).status ==
                ogc::NifGeometryStatus::unsupportedEndian,
            "wrong endian is explicit");

        auto badFooter = BuildBasic();
        SetLittle32(badFooter.bytes, badFooter.bytes.size() - 8u, 2u);
        Require(
            ogc::DecodeSseGrassNifGeometry(badFooter.bytes).status ==
                ogc::NifGeometryStatus::invalidFooter,
            "wrong footer is explicit");

        auto trailing = BuildBasic();
        trailing.bytes.push_back(std::byte{});
        Require(
            ogc::DecodeSseGrassNifGeometry(trailing.bytes).status ==
                ogc::NifGeometryStatus::invalidBlockTable,
            "trailing data is rejected by block framing");

        const auto badRoot = BuildNif({
            { "BSValueNode", BuildRoot(std::array{ std::uint32_t{ 1u } }) },
            { "BSTriShape", BuildShape("BSTriShape", 1u, 1u) },
        });
        Require(
            ogc::DecodeSseGrassNifGeometry(badRoot.bytes).status ==
                ogc::NifGeometryStatus::invalidRoot,
            "block zero must use a supported NiNode-family layout");

        const auto noChild = BuildNif({
            { "NiNode", BuildRoot({}) },
            { "BSTriShape", BuildShape("BSTriShape", 1u, 1u) },
        });
        Require(
            ogc::DecodeSseGrassNifGeometry(noChild.bytes).status ==
                ogc::NifGeometryStatus::missingRootChild,
            "missing child zero is explicit");

        const auto nullChild = BuildNif({
            { "NiNode", BuildRoot(std::array{ kNoReference }) },
            { "BSTriShape", BuildShape("BSTriShape", 1u, 1u) },
        });
        Require(
            ogc::DecodeSseGrassNifGeometry(nullChild.bytes).status ==
                ogc::NifGeometryStatus::invalidRootChild,
            "null child zero is explicit");

        const auto selfChild = BuildNif({
            { "NiNode", BuildRoot(std::array{ std::uint32_t{ 0u } }) },
            { "BSTriShape", BuildShape("BSTriShape", 1u, 1u) },
        });
        Require(
            ogc::DecodeSseGrassNifGeometry(selfChild.bytes).status ==
                ogc::NifGeometryStatus::invalidRootChild,
            "self-referential child zero is explicit");

        const auto outOfRangeChild = BuildNif({
            { "NiNode", BuildRoot(std::array{ std::uint32_t{ 2u } }) },
            { "BSTriShape", BuildShape("BSTriShape", 1u, 1u) },
        });
        Require(
            ogc::DecodeSseGrassNifGeometry(outOfRangeChild.bytes).status ==
                ogc::NifGeometryStatus::invalidRootChild,
            "out-of-range child zero is explicit");
    }

    void TestGeometryConsistencyAndBounds()
    {
        auto malformed = BuildBasic();
        SetLittle32(
            malformed.bytes,
            malformed.blockOffsets[1] + 112u,
            1u);
        Require(
            ogc::DecodeSseGrassNifGeometry(malformed.bytes).status ==
                ogc::NifGeometryStatus::malformedGeometry,
            "inconsistent shape data size is rejected");

        const auto empty = BuildBasic("BSTriShape", 0u, 47u);
        const auto emptyResult = ogc::DecodeSseGrassNifGeometry(empty.bytes);
        Require(
            emptyResult.status == ogc::NifGeometryStatus::emptyGeometry &&
                emptyResult.metadata.vertexCount == 47u,
            "zero geometry count has distinct status and metadata");

        const auto fullRange = BuildBasic(
            "BSTriShape",
            (std::numeric_limits<std::uint16_t>::max)(),
            1u);
        const auto fullRangeResult =
            ogc::DecodeSseGrassNifGeometry(fullRange.bytes);
        Require(
            fullRangeResult &&
                fullRangeResult.metadata.triangleCount == 65535u,
            "full u16 triangle count remains exact");

        const auto valid = BuildBasic();
        for (std::size_t size = 0; size < valid.bytes.size(); ++size) {
            const auto result = ogc::DecodeSseGrassNifGeometry(
                std::span<const std::byte>(valid.bytes).first(size));
            Require(!result, "every strict prefix truncation is rejected");
        }
    }

    void TestOrderedGrassGeometryCatalog()
    {
        auto first = BuildBasic("BSTriShape", 54u, 47u);
        auto second = BuildBasic("BSMeshLODTriShape", 7u, 9u);
        const auto high = ogc::CreateInMemoryAssetSource(
            "high",
            {
                { "meshes/grass/first.nif", first.bytes },
                { "meshes/grass/second.nif", second.bytes },
            });
        Require(static_cast<bool>(high), "create catalog memory source");
        const std::array sources{ high.source };
        const std::array requests{
            ogc::GrassGeometryRequest{
                { "base.esm", 0x123u },
                "Grass\\First.nif",
            },
            ogc::GrassGeometryRequest{
                { "mod.esp", 0x456u },
                "Meshes/Grass/SECOND.NIF",
            },
        };
        const auto catalog = ogc::ResolveGrassGeometryCatalog(
            requests,
            sources);
        Require(catalog && catalog.entries.size() == 2u,
            "resolve ordered geometry catalog");
        Require(
            catalog.entries[0].assembly.grass == requests[0].grass &&
                catalog.entries[0].assembly.triangleCount == 54u &&
                catalog.entries[0].assembly.vertexCount == 47u &&
                catalog.entries[0].normalizedModelPath ==
                    "meshes/grass/first.nif" &&
                catalog.entries[0].provenance.sourceName == "high" &&
                catalog.entries[0].childBlockIndex == 1u &&
                catalog.entries[0].rootBlockType == "NiNode" &&
                catalog.entries[0].blockType == "BSTriShape" &&
                catalog.entries[1].assembly.grass == requests[1].grass &&
                catalog.entries[1].blockType == "BSMeshLODTriShape",
            "catalog preserves request identity, counts, type, and provenance");

        const std::array duplicate{ requests[0], requests[0] };
        Require(
            ogc::ResolveGrassGeometryCatalog(duplicate, sources).status ==
                ogc::GrassGeometryCatalogStatus::invalidInput,
            "catalog rejects duplicate grass keys");

        const std::array missing{
            ogc::GrassGeometryRequest{
                { "base.esm", 0x777u },
                "grass/missing.nif",
            },
        };
        Require(
            ogc::ResolveGrassGeometryCatalog(missing, sources).status ==
                ogc::GrassGeometryCatalogStatus::assetNotFound,
            "catalog distinguishes a missing winning asset");

        const auto badSource = ogc::CreateInMemoryAssetSource(
            "bad",
            { { "meshes/grass/bad.nif", { std::byte{} } } });
        Require(static_cast<bool>(badSource), "create malformed NIF source");
        const std::array badSources{ badSource.source };
        const std::array badRequest{
            ogc::GrassGeometryRequest{
                { "base.esm", 0x888u },
                "grass/bad.nif",
            },
        };
        const auto badCatalog = ogc::ResolveGrassGeometryCatalog(
            badRequest,
            badSources);
        Require(
            badCatalog.status ==
                ogc::GrassGeometryCatalogStatus::unsupportedNif &&
                badCatalog.nifStatus == ogc::NifGeometryStatus::truncated,
            "catalog preserves strict NIF failure status");
    }
}

int main()
{
    TestExactMetadata();
    TestSupportedFamilyAndVariablePrefixes();
    TestExactFirstChildSelection();
    TestStockRootSubclassLayout();
    TestLegacyStreamGeometry();
    TestExplicitStructuralFailures();
    TestGeometryConsistencyAndBounds();
    TestOrderedGrassGeometryCatalog();
    std::cout << "NIF geometry tests passed\n";
    return EXIT_SUCCESS;
}
