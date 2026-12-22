#include "ogc/assets/AssetSourceConfig.h"

#include <algorithm>
#include <system_error>
#include <utility>

namespace ogc
{
    namespace
    {
        [[nodiscard]] std::string SourceName(
            std::size_t index,
            ExplicitAssetSourceKind kind)
        {
            return "explicit-asset[" + std::to_string(index) + "]:" +
                (kind == ExplicitAssetSourceKind::looseDataDirectory ?
                    "loose" : "bsa");
        }

        [[nodiscard]] bool HasControlByte(std::string_view value) noexcept
        {
            return std::ranges::any_of(value, [](char character) {
                const auto byte = static_cast<unsigned char>(character);
                return byte < 0x20u || byte == 0x7Fu;
            });
        }

        [[nodiscard]] ExplicitAssetSourceParseResult ParseFailure(
            std::size_t index,
            std::string error)
        {
            return {
                ExplicitAssetSourceStatus::invalidSpecification,
                {},
                std::move(error),
                index,
            };
        }

        [[nodiscard]] ExplicitAssetSourcesResult CreateFailure(
            ExplicitAssetSourceStatus status,
            std::size_t index,
            std::string error)
        {
            return {
                status,
                {},
                {},
                std::move(error),
                index,
            };
        }

        [[nodiscard]] bool IsValidKind(ExplicitAssetSourceKind kind) noexcept
        {
            return kind == ExplicitAssetSourceKind::looseDataDirectory ||
                kind == ExplicitAssetSourceKind::sseBsaArchive;
        }
    }

    ExplicitAssetSourceParseResult ParseExplicitAssetSourceSpecs(
        std::span<const std::string_view> inputs)
    {
        if (inputs.size() > kMaximumExplicitAssetSources) {
            return ParseFailure(
                kMaximumExplicitAssetSources,
                "explicit asset source count exceeds the configured limit");
        }
        std::vector<ExplicitAssetSourceSpec> specifications;
        specifications.reserve(inputs.size());
        for (std::size_t index = 0; index < inputs.size(); ++index) {
            const auto input = inputs[index];
            const auto separator = input.find('=');
            if (separator == std::string_view::npos) {
                return ParseFailure(
                    index,
                    "asset source must use loose=<Data directory> or bsa=<archive>");
            }
            const auto kindText = input.substr(0, separator);
            const auto pathText = input.substr(separator + 1u);
            ExplicitAssetSourceKind kind{};
            if (kindText == "loose") {
                kind = ExplicitAssetSourceKind::looseDataDirectory;
            }
            else if (kindText == "bsa") {
                kind = ExplicitAssetSourceKind::sseBsaArchive;
            }
            else {
                return ParseFailure(
                    index,
                    "asset source kind must be exactly 'loose' or 'bsa'");
            }
            if (pathText.empty()) {
                return ParseFailure(index, "asset source path is empty");
            }
            if (pathText.size() > kMaximumExplicitAssetSourcePathBytes) {
                return ParseFailure(
                    index,
                    "asset source path exceeds the configured byte limit");
            }
            if (HasControlByte(pathText)) {
                return ParseFailure(
                    index,
                    "asset source path contains a control byte");
            }
            specifications.push_back({
                kind,
                std::filesystem::path(std::string(pathText)),
                index,
                SourceName(index, kind),
            });
        }
        return {
            ExplicitAssetSourceStatus::ready,
            std::move(specifications),
            {},
            std::nullopt,
        };
    }

    ExplicitAssetSourcesResult CreateExplicitAssetSources(
        std::span<const ExplicitAssetSourceSpec> specifications)
    {
        if (specifications.size() > kMaximumExplicitAssetSources) {
            return CreateFailure(
                ExplicitAssetSourceStatus::invalidSpecification,
                kMaximumExplicitAssetSources,
                "explicit asset source count exceeds the configured limit");
        }
        for (std::size_t index = 0; index < specifications.size(); ++index) {
            const auto& specification = specifications[index];
            if (!IsValidKind(specification.kind) ||
                specification.inputIndex != index ||
                specification.sourceName != SourceName(index, specification.kind) ||
                specification.path.empty()) {
                return CreateFailure(
                    ExplicitAssetSourceStatus::invalidSpecification,
                    index,
                    "asset source specification was not produced in canonical input order");
            }

            std::error_code error;
            if (specification.kind ==
                ExplicitAssetSourceKind::looseDataDirectory) {
                if (!std::filesystem::is_directory(specification.path, error) ||
                    error) {
                    return CreateFailure(
                        ExplicitAssetSourceStatus::invalidPath,
                        index,
                        "loose asset source is not a readable Data directory");
                }
            }
            else {
                const auto status = std::filesystem::symlink_status(
                    specification.path,
                    error);
                if (error || !std::filesystem::is_regular_file(status)) {
                    return CreateFailure(
                        ExplicitAssetSourceStatus::invalidPath,
                        index,
                        "BSA asset source is not a regular file");
                }
            }
        }

        std::vector<AssetSourcePtr> sources;
        sources.reserve(specifications.size());
        for (std::size_t index = 0; index < specifications.size(); ++index) {
            const auto& specification = specifications[index];
            AssetSourceCreateResult source;
            if (specification.kind ==
                ExplicitAssetSourceKind::looseDataDirectory) {
                source = CreateLooseDirectoryAssetSource(
                    specification.sourceName,
                    specification.path);
            }
            else {
                source = CreateSseBsaAssetSource(
                    specification.sourceName,
                    specification.path);
            }
            if (!source) {
                return CreateFailure(
                    ExplicitAssetSourceStatus::providerError,
                    index,
                    "failed to construct " + specification.sourceName +
                        ": " + source.error);
            }
            sources.push_back(std::move(source.source));
        }

        return {
            ExplicitAssetSourceStatus::ready,
            std::vector<ExplicitAssetSourceSpec>(
                specifications.begin(),
                specifications.end()),
            std::move(sources),
            {},
            std::nullopt,
        };
    }
}
