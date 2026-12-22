#pragma once

#include "ogc/assets/AssetProvider.h"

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
    inline constexpr std::size_t kMaximumExplicitAssetSources = 4096u;
    inline constexpr std::size_t kMaximumExplicitAssetSourcePathBytes = 32768u;

    enum class ExplicitAssetSourceKind : std::uint8_t
    {
        looseDataDirectory,
        sseBsaArchive,
    };

    struct ExplicitAssetSourceSpec
    {
        ExplicitAssetSourceKind kind{};
        std::filesystem::path path;
        std::size_t inputIndex{};
        std::string sourceName;
    };

    enum class ExplicitAssetSourceStatus : std::uint8_t
    {
        ready,
        invalidSpecification,
        invalidPath,
        providerError,
    };

    struct ExplicitAssetSourceParseResult
    {
        ExplicitAssetSourceStatus status{
            ExplicitAssetSourceStatus::invalidSpecification
        };
        std::vector<ExplicitAssetSourceSpec> specifications;
        std::string error;
        std::optional<std::size_t> errorInputIndex;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == ExplicitAssetSourceStatus::ready;
        }
    };

    struct ExplicitAssetSourcesResult
    {
        ExplicitAssetSourceStatus status{
            ExplicitAssetSourceStatus::invalidSpecification
        };
        std::vector<ExplicitAssetSourceSpec> specifications;
        std::vector<AssetSourcePtr> sources;
        std::string error;
        std::optional<std::size_t> errorInputIndex;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == ExplicitAssetSourceStatus::ready;
        }
    };

    // Parses repeatable caller values in highest-to-lowest priority order.
    // Accepted forms are exactly `loose=<Data directory>` and
    // `bsa=<Skyrim SE v105 archive>`. Paths are never discovered implicitly.
    [[nodiscard]] ExplicitAssetSourceParseResult ParseExplicitAssetSourceSpecs(
        std::span<const std::string_view> inputs);

    // Validates every path before constructing any published result. Returned
    // sources retain specification order and can be passed directly to
    // ResolveGrassModelAsset, whose first found source wins.
    [[nodiscard]] ExplicitAssetSourcesResult CreateExplicitAssetSources(
        std::span<const ExplicitAssetSourceSpec> specifications);
}
