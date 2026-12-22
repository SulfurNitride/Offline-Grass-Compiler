#include "ogc/assets/AssetSourceConfig.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    class TemporaryDirectory
    {
    public:
        TemporaryDirectory()
        {
            const auto root = std::filesystem::temp_directory_path();
            for (std::size_t attempt = 0; attempt < 128u; ++attempt) {
                path_ = root /
                    ("offline-asset-source-config-test-" +
                     std::to_string(reinterpret_cast<std::uintptr_t>(this)) +
                     "-" + std::to_string(attempt));
                std::error_code error;
                if (std::filesystem::create_directory(path_, error)) {
                    return;
                }
            }
            Require(false, "create temporary asset-source directory");
        }

        ~TemporaryDirectory()
        {
            std::error_code error;
            std::filesystem::remove_all(path_, error);
        }

        [[nodiscard]] const std::filesystem::path& Path() const noexcept
        {
            return path_;
        }

    private:
        std::filesystem::path path_;
    };

    template <class T>
    void AppendLittle(std::vector<std::byte>& bytes, T value)
    {
        for (std::size_t index = 0; index < sizeof(T); ++index) {
            bytes.push_back(static_cast<std::byte>(
                (static_cast<std::uint64_t>(value) >> (index * 8u)) & 0xFFu));
        }
    }

    void AppendText(std::vector<std::byte>& bytes, std::string_view value)
    {
        for (const auto character : value) {
            bytes.push_back(static_cast<std::byte>(
                static_cast<unsigned char>(character)));
        }
    }

    void WriteBytes(
        const std::filesystem::path& path,
        std::span<const std::byte> bytes)
    {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream stream(path, std::ios::binary);
        Require(static_cast<bool>(stream), "open synthetic asset output");
        stream.write(
            reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        Require(static_cast<bool>(stream), "write synthetic asset output");
    }

    std::vector<std::byte> BuildSyntheticSseBsa(
        std::string_view fileName,
        std::span<const std::byte> payload)
    {
        constexpr std::string_view folder = "Meshes\\Landscape\\Grass";
        constexpr std::uint32_t headerSize = 36u;
        constexpr std::uint32_t folderRecordSize = 24u;
        const auto folderNameBytes = static_cast<std::uint32_t>(
            folder.size() + 1u);
        const auto fileNameBytes = static_cast<std::uint32_t>(
            fileName.size() + 1u);
        const auto metadataSize = headerSize + folderRecordSize + 1u +
            folderNameBytes + 16u + fileNameBytes;

        std::vector<std::byte> bytes;
        AppendText(bytes, std::string_view("BSA\0", 4u));
        AppendLittle<std::uint32_t>(bytes, 105u);
        AppendLittle<std::uint32_t>(bytes, headerSize);
        AppendLittle<std::uint32_t>(bytes, 0x1u | 0x2u);
        AppendLittle<std::uint32_t>(bytes, 1u);
        AppendLittle<std::uint32_t>(bytes, 1u);
        AppendLittle<std::uint32_t>(bytes, folderNameBytes);
        AppendLittle<std::uint32_t>(bytes, fileNameBytes);
        AppendLittle<std::uint32_t>(bytes, 0x1u);

        AppendLittle<std::uint64_t>(bytes, 0u);
        AppendLittle<std::uint32_t>(bytes, 1u);
        AppendLittle<std::uint32_t>(bytes, 0u);
        AppendLittle<std::uint64_t>(
            bytes,
            headerSize + folderRecordSize + fileNameBytes);

        AppendLittle<std::uint8_t>(
            bytes,
            static_cast<std::uint8_t>(folderNameBytes));
        AppendText(bytes, folder);
        AppendLittle<std::uint8_t>(bytes, 0u);

        AppendLittle<std::uint64_t>(bytes, 0u);
        AppendLittle<std::uint32_t>(
            bytes,
            static_cast<std::uint32_t>(payload.size()));
        AppendLittle<std::uint32_t>(bytes, metadataSize);
        AppendText(bytes, fileName);
        AppendLittle<std::uint8_t>(bytes, 0u);
        Require(bytes.size() == metadataSize, "synthetic BSA metadata size");
        bytes.insert(bytes.end(), payload.begin(), payload.end());
        return bytes;
    }

    ogc::ExplicitAssetSourceParseResult Parse(
        std::span<const std::string> inputs)
    {
        std::vector<std::string_view> views;
        views.reserve(inputs.size());
        for (const auto& input : inputs) {
            views.push_back(input);
        }
        return ogc::ParseExplicitAssetSourceSpecs(views);
    }

    void TestExactSyntaxAndOrder()
    {
        const std::array inputs{
            std::string("loose=/highest=priority/Data"),
            std::string("bsa=relative/archive.bsa"),
        };
        const auto parsed = Parse(inputs);
        Require(static_cast<bool>(parsed), "parse exact explicit source syntax");
        Require(
            parsed.specifications.size() == 2u &&
                parsed.specifications[0].kind ==
                    ogc::ExplicitAssetSourceKind::looseDataDirectory &&
                parsed.specifications[0].path ==
                    std::filesystem::path("/highest=priority/Data") &&
                parsed.specifications[0].inputIndex == 0u &&
                parsed.specifications[0].sourceName ==
                    "explicit-asset[0]:loose" &&
                parsed.specifications[1].kind ==
                    ogc::ExplicitAssetSourceKind::sseBsaArchive &&
                parsed.specifications[1].sourceName ==
                    "explicit-asset[1]:bsa",
            "preserve exact specification order and provenance names");

        const std::array<std::string, 0> empty{};
        const auto emptyParsed = Parse(empty);
        Require(
            emptyParsed && emptyParsed.specifications.empty(),
            "empty explicit list performs no discovery");

        const std::array invalid{
            std::string(""),
            std::string("loose"),
            std::string("LOOSE=/Data"),
            std::string("loose="),
            std::string("memory=/Data"),
            std::string("bsa=bad\npath"),
        };
        for (const auto& input : invalid) {
            const std::array one{ input };
            const auto result = Parse(one);
            Require(
                result.status ==
                        ogc::ExplicitAssetSourceStatus::invalidSpecification &&
                    result.errorInputIndex == 0u && !result.error.empty(),
                "reject malformed explicit source token");
        }

        const std::string oversizedPath(
            ogc::kMaximumExplicitAssetSourcePathBytes + 1u,
            'x');
        const std::array oversizedInput{
            std::string("loose=") + oversizedPath };
        Require(
            Parse(oversizedInput).status ==
                ogc::ExplicitAssetSourceStatus::invalidSpecification,
            "reject oversized explicit source path");

        const std::vector<std::string_view> tooMany(
            ogc::kMaximumExplicitAssetSources + 1u,
            "loose=/Data");
        const auto tooManyResult =
            ogc::ParseExplicitAssetSourceSpecs(tooMany);
        Require(
            tooManyResult.status ==
                    ogc::ExplicitAssetSourceStatus::invalidSpecification &&
                tooManyResult.errorInputIndex ==
                    ogc::kMaximumExplicitAssetSources,
            "reject oversized explicit source list before parsing entries");
    }

    void TestLoosePriorityAndProvenance()
    {
        TemporaryDirectory directory;
        const auto high = directory.Path() / "High Data";
        const auto low = directory.Path() / "Low Data";
        const std::array highBytes{ std::byte{ 0x11 }, std::byte{ 0x22 } };
        const std::array lowBytes{ std::byte{ 0xAA }, std::byte{ 0xBB } };
        WriteBytes(high / "Meshes/Landscape/Grass/Same.nif", highBytes);
        WriteBytes(low / "meshes/landscape/grass/same.NIF", lowBytes);

        const std::array inputs{
            std::string("loose=") + high.string(),
            std::string("loose=") + low.string(),
        };
        const auto parsed = Parse(inputs);
        Require(static_cast<bool>(parsed), "parse two loose sources");
        const auto configured = ogc::CreateExplicitAssetSources(
            parsed.specifications);
        Require(
            configured && configured.sources.size() == 2u &&
                configured.specifications[0].path == high &&
                configured.specifications[1].path == low,
            "construct loose sources without reordering specifications");
        const auto resolved = ogc::ResolveGrassModelAsset(
            "Landscape\\Grass\\same.nif",
            configured.sources);
        Require(
            resolved && resolved.bytes ==
                    std::vector<std::byte>(highBytes.begin(), highBytes.end()) &&
                resolved.provenance.kind == ogc::AssetSourceKind::looseFile &&
                resolved.provenance.sourceName == "explicit-asset[0]:loose",
            "highest-priority loose source wins with stable provenance");

        const std::array reversedInputs{
            std::string("loose=") + low.string(),
            std::string("loose=") + high.string(),
        };
        const auto reversedParsed = Parse(reversedInputs);
        const auto reversed = ogc::CreateExplicitAssetSources(
            reversedParsed.specifications);
        const auto reversedResolved = ogc::ResolveGrassModelAsset(
            "meshes/landscape/grass/same.nif",
            reversed.sources);
        Require(
            reversedResolved && reversedResolved.bytes ==
                    std::vector<std::byte>(lowBytes.begin(), lowBytes.end()),
            "caller order alone controls loose priority");
    }

    void TestBsaConstructionAndMixedFallback()
    {
        TemporaryDirectory directory;
        const auto loose = directory.Path() / "Data";
        std::filesystem::create_directories(loose);
        const auto archive = directory.Path() / "Synthetic Meshes.bsa";
        const std::array payload{
            std::byte{ 0x41 }, std::byte{ 0x42 }, std::byte{ 0x43 } };
        const auto archiveBytes = BuildSyntheticSseBsa(
            "Archive.nif",
            payload);
        WriteBytes(archive, archiveBytes);

        const std::array inputs{
            std::string("loose=") + loose.string(),
            std::string("bsa=") + archive.string(),
        };
        const auto parsed = Parse(inputs);
        const auto configured = ogc::CreateExplicitAssetSources(
            parsed.specifications);
        Require(
            configured && configured.sources.size() == 2u,
            "construct mixed loose and SSE BSA sources");
        const auto resolved = ogc::ResolveGrassModelAsset(
            "landscape/grass/archive.nif",
            configured.sources);
        Require(
            resolved && resolved.bytes ==
                    std::vector<std::byte>(payload.begin(), payload.end()) &&
                resolved.provenance.kind == ogc::AssetSourceKind::bsaArchive &&
                resolved.provenance.sourceName == "explicit-asset[1]:bsa" &&
                resolved.provenance.location.find("Synthetic Meshes.bsa::") !=
                    std::string::npos,
            "lower-priority BSA supplies a loose miss with provenance");
    }

    void TestPreflightAndProviderFailures()
    {
        TemporaryDirectory directory;
        const auto valid = directory.Path() / "Data";
        std::filesystem::create_directories(valid);
        const std::array missingInputs{
            std::string("loose=") + valid.string(),
            std::string("bsa=") +
                (directory.Path() / "Missing.bsa").string(),
        };
        const auto missingParsed = Parse(missingInputs);
        const auto missing = ogc::CreateExplicitAssetSources(
            missingParsed.specifications);
        Require(
            missing.status == ogc::ExplicitAssetSourceStatus::invalidPath &&
                missing.errorInputIndex == 1u && missing.sources.empty() &&
                missing.specifications.empty(),
            "validate every path before publishing any provider");

        const auto collision = directory.Path() / "Collision Data";
        const std::array first{ std::byte{ 1u } };
        const std::array second{ std::byte{ 2u } };
        WriteBytes(collision / "Meshes/A.nif", first);
        WriteBytes(collision / "meshes/a.NIF", second);
        // Windows: names that differ only in case are one file.
        const bool oneFile = std::filesystem::equivalent(
            collision / "Meshes/A.nif", collision / "meshes/a.NIF");
        const std::array collisionInputs{
            std::string("loose=") + collision.string() };
        const auto collisionParsed = Parse(collisionInputs);
        const auto collisionResult = ogc::CreateExplicitAssetSources(
            collisionParsed.specifications);
        Require(
            oneFile ||
                (collisionResult.status ==
                        ogc::ExplicitAssetSourceStatus::providerError &&
                    collisionResult.errorInputIndex == 0u &&
                    collisionResult.error.find("collision") != std::string::npos),
            "surface existing provider validation without partial result");

        auto noncanonical = collisionParsed.specifications;
        noncanonical[0].sourceName = "caller-name";
        const auto rejected = ogc::CreateExplicitAssetSources(noncanonical);
        Require(
            rejected.status ==
                ogc::ExplicitAssetSourceStatus::invalidSpecification,
            "reject manually reordered or renamed specifications");
    }
}

int main()
{
    TestExactSyntaxAndOrder();
    TestLoosePriorityAndProvenance();
    TestBsaConstructionAndMixedFallback();
    TestPreflightAndProviderFailures();
    std::cout << "asset source config tests passed\n";
    return EXIT_SUCCESS;
}
