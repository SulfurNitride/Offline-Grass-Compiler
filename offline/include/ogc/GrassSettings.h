#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    inline constexpr std::string_view kGrassSettingsSection = "Grass";
    inline constexpr std::string_view kMinGrassSizeSettingKey =
        "iMinGrassSize";
    inline constexpr std::string_view kMaxGrassTypesPerTexureSettingKey =
        "iMaxGrassTypesPerTexure";
    inline constexpr std::string_view kCorrectedMaxGrassTypesPerTextureAlias =
        "iMaxGrassTypesPerTexture";
    inline constexpr std::string_view kTexturePctThresholdSettingKey =
        "fTexturePctThreshold";

    inline constexpr std::int32_t kMinGrassSizeCompiledDefault = 20;
    inline constexpr std::int32_t
        kMaxGrassTypesPerTexureCompiledDefault = 2;
    inline constexpr float kTexturePctThresholdCompiledDefault = 0.0F;
    inline constexpr float kTexturePctThresholdAboveOneValue = 0.9F;
    inline constexpr std::size_t kMaximumGrassSettingsFileSize =
        1024u * 1024u;

    enum class GrassSettingSourceKind
    {
        compiledDefault,
        settingsFile,
        commandLine,
    };

    struct GrassSettingProvenance
    {
        GrassSettingSourceKind kind{ GrassSettingSourceKind::compiledDefault };
        std::string source{ "compiled-default" };
        std::optional<std::size_t> inputIndex;
        std::optional<std::size_t> line;

        [[nodiscard]] bool operator==(
            const GrassSettingProvenance&) const = default;
    };

    template <class T>
    struct SourcedGrassSetting
    {
        T raw{};
        T effective{};
        GrassSettingProvenance provenance;

        [[nodiscard]] bool operator==(
            const SourcedGrassSetting&) const = default;
    };

    struct GrassSettings
    {
        SourcedGrassSetting<std::int32_t> minGrassSize{
            kMinGrassSizeCompiledDefault,
            kMinGrassSizeCompiledDefault,
            {},
        };
        SourcedGrassSetting<std::int32_t> maxGrassTypesPerTexure{
            kMaxGrassTypesPerTexureCompiledDefault,
            kMaxGrassTypesPerTexureCompiledDefault,
            {},
        };
        SourcedGrassSetting<float> texturePctThreshold{
            kTexturePctThresholdCompiledDefault,
            kTexturePctThresholdCompiledDefault,
            {},
        };
    };

    struct GrassSettingsTextInput
    {
        std::string sourcePath;
        std::string_view text;
    };

    struct GrassSettingsInputMetadata
    {
        std::string sourcePath;
        std::size_t bytes{};
        std::string sha256;

        [[nodiscard]] bool operator==(
            const GrassSettingsInputMetadata&) const = default;
    };

    struct LoadedGrassSettings
    {
        GrassSettings settings;
        std::vector<GrassSettingsInputMetadata> inputs;
    };

    template <class T>
    struct TypedGrassSettingOverride
    {
        T value{};
        std::string source;
    };

    struct GrassSettingsOverrides
    {
        std::optional<TypedGrassSettingOverride<std::int32_t>> minGrassSize;
        std::optional<TypedGrassSettingOverride<std::int32_t>>
            maxGrassTypesPerTexure;
        std::optional<TypedGrassSettingOverride<float>> texturePctThreshold;
    };

    template <class T>
    struct GrassSettingsResult
    {
        T value;
        std::string error;
        std::string errorPath;
        std::optional<std::size_t> errorInputIndex;
        std::optional<std::size_t> errorLine;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty();
        }
    };

    [[nodiscard]] float NormalizeGrassSettingsTextureThreshold(
        float threshold) noexcept;

    [[nodiscard]] std::string ComputeSha256(
        std::span<const std::byte> bytes);

    [[nodiscard]] GrassSettingsResult<GrassSettings> ResolveGrassSettings(
        std::span<const GrassSettingsTextInput> inputs);

    [[nodiscard]] GrassSettingsResult<LoadedGrassSettings>
        LoadExplicitGrassSettingsFiles(
            std::span<const std::filesystem::path> paths);

    [[nodiscard]] GrassSettingsResult<GrassSettings>
        ApplyGrassSettingsOverrides(
            GrassSettings settings,
            const GrassSettingsOverrides& overrides);
}
