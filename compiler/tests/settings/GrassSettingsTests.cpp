#include "ogc/settings/GrassSettings.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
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
            for (std::size_t attempt = 0; attempt < 128; ++attempt) {
                path_ = root /
                    ("offline-grass-settings-test-" +
                     std::to_string(
                         reinterpret_cast<std::uintptr_t>(this)) +
                     "-" + std::to_string(attempt));
                std::error_code error;
                if (std::filesystem::create_directory(path_, error)) {
                    return;
                }
            }
            Require(false, "create temporary settings directory");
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

    void WriteText(const std::filesystem::path& path, std::string_view text)
    {
        std::ofstream stream(path, std::ios::binary);
        Require(static_cast<bool>(stream), "open temporary settings file");
        stream.write(text.data(), static_cast<std::streamsize>(text.size()));
        Require(static_cast<bool>(stream), "write temporary settings file");
    }

    void TestDefaultsAndExactNames()
    {
        const auto resolved = ogc::ResolveGrassSettings({});
        Require(static_cast<bool>(resolved), "resolve compiled settings defaults");
        Require(
            resolved.value.minGrassSize.raw == 20 &&
                resolved.value.maxGrassTypesPerTexure.raw == 2 &&
                resolved.value.texturePctThreshold.raw == 0.0F,
            "compiled grass settings defaults");
        Require(
            resolved.value.minGrassSize.provenance.kind ==
                    ogc::GrassSettingSourceKind::compiledDefault &&
                resolved.value.maxGrassTypesPerTexure.provenance.source ==
                    "compiled-default",
            "compiled default provenance");
        Require(
            ogc::kMaxGrassTypesPerTexureSettingKey ==
                    "iMaxGrassTypesPerTexure" &&
                ogc::kCorrectedMaxGrassTypesPerTextureAlias ==
                    "iMaxGrassTypesPerTexture",
            "engine misspelling is explicit");
    }

    void TestOrderedMergeAndProvenance()
    {
        const std::string first =
            "\xEF\xBB\xBF[Grass]\r\n"
            "iMinGrassSize = 20\r\n"
            "iMaxGrassTypesPerTexure=2\r\n"
            "fTexturePctThreshold=1.25\r\n";
        const std::string second =
            "[Display]\nignored=1\n"
            "[Grass]\n"
            "iMinGrassSize=-7\n";
        const std::array inputs{
            ogc::GrassSettingsTextInput{ "base.ini", first },
            ogc::GrassSettingsTextInput{ "override.ini", second },
        };
        const auto resolved = ogc::ResolveGrassSettings(inputs);
        Require(static_cast<bool>(resolved), "resolve ordered settings inputs");
        Require(
            resolved.value.minGrassSize.raw == -7 &&
                resolved.value.minGrassSize.provenance.source == "override.ini" &&
                resolved.value.minGrassSize.provenance.inputIndex == 1 &&
                resolved.value.minGrassSize.provenance.line == 4,
            "later input wins with exact source provenance");
        Require(
            resolved.value.maxGrassTypesPerTexure.raw == 2 &&
                resolved.value.maxGrassTypesPerTexure.provenance.source ==
                    "base.ini" &&
                resolved.value.maxGrassTypesPerTexure.provenance.line == 3,
            "unreplaced earlier input retained");
        Require(
            resolved.value.texturePctThreshold.raw == 1.25F &&
                resolved.value.texturePctThreshold.effective == 0.9F,
            "texture threshold normalized exactly");
    }

    void TestRejectedInputs()
    {
        const auto duplicate = ogc::ResolveGrassSettings(
            std::array{
                ogc::GrassSettingsTextInput{
                    "duplicate.ini",
                    "[Grass]\niMinGrassSize=20\niMinGrassSize=30\n",
                },
            });
        Require(
            !duplicate && duplicate.errorLine == 3 &&
                duplicate.error.find("duplicate") != std::string::npos,
            "duplicate target in one input rejected");

        const auto typo = ogc::ResolveGrassSettings(
            std::array{
                ogc::GrassSettingsTextInput{
                    "typo.ini",
                    "[Grass]\niMaxGrassTypesPerTexture=2\n",
                },
            });
        Require(
            !typo &&
                typo.error.find("iMaxGrassTypesPerTexure") !=
                    std::string::npos,
            "corrected max-types spelling gets exact diagnostic");

        const std::vector<std::string> invalidIntegers{
            "2147483648", "-2147483649", "12tail", "+12", "" };
        for (const auto& value : invalidIntegers) {
            const std::string text =
                "[Grass]\niMinGrassSize=" + value + "\n";
            Require(
                !ogc::ResolveGrassSettings(std::array{
                    ogc::GrassSettingsTextInput{ "integer.ini", text },
                }),
                "non-strict int32 rejected");
        }

        const std::vector<std::string> invalidFloats{
            "nan", "inf", "-inf", "0.5tail", "+0.5", "" };
        for (const auto& value : invalidFloats) {
            const std::string text =
                "[Grass]\nfTexturePctThreshold=" + value + "\n";
            Require(
                !ogc::ResolveGrassSettings(std::array{
                    ogc::GrassSettingsTextInput{ "float.ini", text },
                }),
                "non-finite or non-strict float rejected");
        }
    }

    void TestTypedOverrides()
    {
        ogc::GrassSettingsOverrides overrides{};
        overrides.minGrassSize = { -1, "--min-grass-size" };
        overrides.maxGrassTypesPerTexure = {
            9,
            "--max-grass-types-per-texure",
        };
        overrides.texturePctThreshold = {
            -0.25F,
            "--texture-pct-threshold",
        };
        const auto applied = ogc::ApplyGrassSettingsOverrides({}, overrides);
        Require(static_cast<bool>(applied), "apply typed settings overrides");
        Require(
            applied.value.minGrassSize.raw == -1 &&
                applied.value.minGrassSize.provenance.kind ==
                    ogc::GrassSettingSourceKind::commandLine &&
                applied.value.minGrassSize.provenance.source ==
                    "--min-grass-size",
            "integer override provenance");
        Require(
            applied.value.maxGrassTypesPerTexure.raw == 9 &&
                applied.value.texturePctThreshold.raw == -0.25F &&
                applied.value.texturePctThreshold.effective == 0.0F,
            "typed overrides preserve raw and normalized values");

        ogc::GrassSettingsOverrides invalid{};
        invalid.texturePctThreshold = {
            (std::numeric_limits<float>::infinity)(),
            "--texture-pct-threshold",
        };
        Require(
            !ogc::ApplyGrassSettingsOverrides({}, invalid),
            "non-finite typed float override rejected");
    }

    void TestExplicitFileLoading()
    {
        TemporaryDirectory directory;
        const auto base = directory.Path() / "base.ini";
        const auto override = directory.Path() / "override.ini";
        WriteText(base, "[Grass]\niMinGrassSize=20\n");
        WriteText(override, "[Grass]\niMinGrassSize=50\n");
        const std::array paths{ base, override };
        const auto loaded = ogc::LoadExplicitGrassSettingsFiles(paths);
        Require(static_cast<bool>(loaded), "load explicit settings paths");
        Require(
            loaded.value.settings.minGrassSize.raw == 50 &&
                loaded.value.settings.minGrassSize.provenance.source ==
                    override.string() &&
                loaded.value.settings.minGrassSize.provenance.inputIndex == 1,
            "explicit file order and path provenance");
        Require(
            loaded.value.inputs.size() == 2 &&
                loaded.value.inputs[0].sourcePath == base.string() &&
                loaded.value.inputs[0].bytes == 25 &&
                loaded.value.inputs[1].sourcePath == override.string() &&
                loaded.value.inputs[1].bytes == 25,
            "explicit file metadata preserves caller order and byte counts");

        const std::array missing{ directory.Path() / "missing.ini" };
        const auto failed = ogc::LoadExplicitGrassSettingsFiles(missing);
        Require(
            !failed && failed.errorInputIndex == 0 &&
                failed.errorPath == missing[0].string(),
            "missing explicit settings path reported");
    }

    void TestSha256VectorsAndImmutableSnapshot()
    {
        TemporaryDirectory directory;
        const auto empty = directory.Path() / "empty.ini";
        const auto abc = directory.Path() / "abc.ini";
        WriteText(empty, "");
        WriteText(abc, "abc");
        const auto vectors = ogc::LoadExplicitGrassSettingsFiles(
            std::array{ empty, abc });
        Require(static_cast<bool>(vectors), "load SHA-256 vector files");
        Require(
            vectors.value.inputs.size() == 2 &&
                vectors.value.inputs[0].bytes == 0 &&
                vectors.value.inputs[0].sha256 ==
                    "e3b0c44298fc1c149afbf4c8996fb924"
                    "27ae41e4649b934ca495991b7852b855" &&
                vectors.value.inputs[1].bytes == 3 &&
                vectors.value.inputs[1].sha256 ==
                    "ba7816bf8f01cfea414140de5dae2223"
                    "b00361a396177a9cb410ff61f20015ad",
            "standard empty and abc SHA-256 vectors");
        constexpr std::string_view abcText = "abc";
        Require(
            ogc::ComputeSha256({}) == vectors.value.inputs[0].sha256 &&
                ogc::ComputeSha256(std::as_bytes(std::span<const char>(
                    abcText.data(), abcText.size()))) ==
                    vectors.value.inputs[1].sha256,
            "public byte-span SHA-256 matches file provenance vectors");
        // Two-block padding, and a million bytes through the block loop
        // (the x86 SHA-extension path when the CPU has it).
        constexpr std::string_view twoBlock =
            "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
        const std::string million(1'000'000, 'a');
        Require(
            ogc::ComputeSha256(std::as_bytes(std::span<const char>(
                twoBlock.data(), twoBlock.size()))) ==
                    "248d6a61d20638b8e5c026930c3e6039"
                    "a33ce45964ff2167f6ecedd419db06c1" &&
                ogc::ComputeSha256(std::as_bytes(std::span<const char>(
                    million.data(), million.size()))) ==
                    "cdc76e5c9914fb9281a1c7e284d73e67"
                    "f1809a48a497200e046d39ccc7112cd0",
            "standard multi-block SHA-256 vectors");

        const auto snapshot = directory.Path() / "snapshot.ini";
        constexpr std::string_view original =
            "[Grass]\niMinGrassSize=42\n";
        WriteText(snapshot, original);
        const auto loaded = ogc::LoadExplicitGrassSettingsFiles(
            std::array{ snapshot });
        Require(static_cast<bool>(loaded), "load immutable settings snapshot");
        const auto metadata = loaded.value.inputs[0];
        WriteText(snapshot, "[Grass]\niMinGrassSize=99\ntrailing=changed\n");
        Require(
            loaded.value.settings.minGrassSize.raw == 42 &&
                metadata.bytes == original.size() &&
                metadata.sha256 ==
                    "28a1ec2c3c257dc8a13598379f849d8c"
                    "b795d16c6bd98c2f2a1de933cde78fa9" &&
                metadata == loaded.value.inputs[0],
            "parsed settings and metadata remain one owned byte snapshot");
    }

    void TestExplicitFileSizeLimit()
    {
        TemporaryDirectory directory;
        const auto oversized = directory.Path() / "oversized.ini";
        WriteText(
            oversized,
            std::string(ogc::kMaximumGrassSettingsFileSize + 1, 'x'));
        const auto loaded = ogc::LoadExplicitGrassSettingsFiles(
            std::array{ oversized });
        Require(
            !loaded && loaded.errorInputIndex == 0 &&
                loaded.error.find("1 MiB") != std::string::npos,
            "explicit settings input size bound is enforced");
    }

    void TestTrailingByteDetectionWithoutRace()
    {
#if defined(__linux__)
        const std::filesystem::path changingSizeFile = "/proc/self/cmdline";
        if (std::filesystem::exists(changingSizeFile)) {
            const auto loaded = ogc::LoadExplicitGrassSettingsFiles(
                std::array{ changingSizeFile });
            Require(
                !loaded &&
                    loaded.error.find("trailing bytes") != std::string::npos,
                "single bounded read detects bytes beyond reported end");
        }
#endif
    }
}

int main()
{
    TestDefaultsAndExactNames();
    TestOrderedMergeAndProvenance();
    TestRejectedInputs();
    TestTypedOverrides();
    TestExplicitFileLoading();
    TestSha256VectorsAndImmutableSnapshot();
    TestExplicitFileSizeLimit();
    TestTrailingByteDetectionWithoutRace();
    std::cout << "Grass settings tests passed\n";
    return EXIT_SUCCESS;
}
