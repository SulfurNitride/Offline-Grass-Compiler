#include "ogc/assets/AssetProvider.h"

#include <algorithm>
#include <fstream>
#include <limits>
#include <map>
#include <system_error>
#include <utility>

namespace ogc
{
    namespace
    {
        struct IndexedAsset
        {
            std::filesystem::path filePath;
            std::string location;
        };

        [[nodiscard]] bool IsAsciiControl(unsigned char byte) noexcept
        {
            return byte < 0x20u || byte == 0x7Fu;
        }

        [[nodiscard]] char FoldAscii(char value) noexcept
        {
            const auto byte = static_cast<unsigned char>(value);
            if (byte >= static_cast<unsigned char>('A') &&
                byte <= static_cast<unsigned char>('Z')) {
                return static_cast<char>(byte + ('a' - 'A'));
            }
            return value;
        }

        [[nodiscard]] bool IsDriveAbsolute(std::string_view path) noexcept
        {
            if (path.size() < 2 || path[1] != ':') {
                return false;
            }
            const auto first = static_cast<unsigned char>(path[0]);
            return (first >= static_cast<unsigned char>('A') &&
                    first <= static_cast<unsigned char>('Z')) ||
                (first >= static_cast<unsigned char>('a') &&
                 first <= static_cast<unsigned char>('z'));
        }

        [[nodiscard]] bool IsCanonicalVirtualPath(
            std::string_view path) noexcept
        {
            const auto normalized = NormalizeDataVirtualPath(path);
            return normalized && normalized.path == path;
        }

        [[nodiscard]] std::string ValidateSourceName(std::string_view name)
        {
            if (name.empty()) {
                return "asset source name is empty";
            }
            if (std::ranges::any_of(name, [](char value) {
                    return IsAsciiControl(static_cast<unsigned char>(value));
                })) {
                return "asset source name contains a control byte";
            }
            return {};
        }

        class MemoryAssetSource final : public AssetSource
        {
        public:
            MemoryAssetSource(
                std::string sourceName,
                std::map<std::string, MemoryAssetEntry> entries) :
                sourceName_(std::move(sourceName)),
                entries_(std::move(entries))
            {}

            [[nodiscard]] AssetReadResult Read(
                std::string_view virtualPath) const override
            {
                if (!IsCanonicalVirtualPath(virtualPath)) {
                    return {
                        AssetReadStatus::error,
                        std::string(virtualPath),
                        {},
                        {},
                        "asset source received a noncanonical virtual path",
                    };
                }
                const auto entry = entries_.find(std::string(virtualPath));
                if (entry == entries_.end()) {
                    return {
                        AssetReadStatus::notFound,
                        std::string(virtualPath),
                        {},
                        {},
                        {},
                    };
                }
                return {
                    AssetReadStatus::found,
                    std::string(virtualPath),
                    entry->second.bytes,
                    {
                        AssetSourceKind::inMemory,
                        sourceName_,
                        entry->second.virtualPath,
                    },
                    {},
                };
            }

        private:
            std::string sourceName_;
            std::map<std::string, MemoryAssetEntry> entries_;
        };

        class LooseDirectoryAssetSource final : public AssetSource
        {
        public:
            LooseDirectoryAssetSource(
                std::string sourceName,
                std::map<std::string, IndexedAsset> entries) :
                sourceName_(std::move(sourceName)),
                entries_(std::move(entries))
            {}

            [[nodiscard]] AssetReadResult Read(
                std::string_view virtualPath) const override
            {
                if (!IsCanonicalVirtualPath(virtualPath)) {
                    return {
                        AssetReadStatus::error,
                        std::string(virtualPath),
                        {},
                        {},
                        "asset source received a noncanonical virtual path",
                    };
                }
                const auto entry = entries_.find(std::string(virtualPath));
                if (entry == entries_.end()) {
                    return {
                        AssetReadStatus::notFound,
                        std::string(virtualPath),
                        {},
                        {},
                        {},
                    };
                }

                std::error_code statusError;
                const auto status = std::filesystem::status(
                    entry->second.filePath,
                    statusError);
                if (statusError || !std::filesystem::is_regular_file(status)) {
                    return {
                        AssetReadStatus::error,
                        std::string(virtualPath),
                        {},
                        {},
                        "indexed loose asset is no longer a regular file",
                    };
                }

                std::ifstream stream(
                    entry->second.filePath,
                    std::ios::binary | std::ios::ate);
                if (!stream) {
                    return {
                        AssetReadStatus::error,
                        std::string(virtualPath),
                        {},
                        {},
                        "failed to open indexed loose asset",
                    };
                }
                const auto end = stream.tellg();
                if (end < 0 ||
                    static_cast<std::uintmax_t>(end) >
                        (std::numeric_limits<std::size_t>::max)() ||
                    static_cast<std::uintmax_t>(end) >
                        static_cast<std::uintmax_t>(
                            (std::numeric_limits<std::streamsize>::max)())) {
                    return {
                        AssetReadStatus::error,
                        std::string(virtualPath),
                        {},
                        {},
                        "loose asset size is not representable",
                    };
                }
                std::vector<std::byte> bytes(static_cast<std::size_t>(end));
                stream.seekg(0, std::ios::beg);
                if (!bytes.empty()) {
                    stream.read(
                        reinterpret_cast<char*>(bytes.data()),
                        static_cast<std::streamsize>(bytes.size()));
                }
                if (!stream && !bytes.empty()) {
                    return {
                        AssetReadStatus::error,
                        std::string(virtualPath),
                        {},
                        {},
                        "failed to read complete loose asset",
                    };
                }
                return {
                    AssetReadStatus::found,
                    std::string(virtualPath),
                    std::move(bytes),
                    {
                        AssetSourceKind::looseFile,
                        sourceName_,
                        entry->second.location,
                    },
                    {},
                };
            }

        private:
            std::string sourceName_;
            std::map<std::string, IndexedAsset> entries_;
        };

        [[nodiscard]] bool IsBelow(
            const std::filesystem::path& relativePath,
            std::string_view folder)
        {
            const auto iterator = relativePath.begin();
            if (iterator == relativePath.end()) {
                return false;
            }
            std::string first = iterator->generic_string();
            std::ranges::transform(first, first.begin(), FoldAscii);
            return first == folder;
        }
    }

    static VirtualAssetPathResult NormalizeBelow(
        std::string_view root,
        std::string_view modelPath)
    {
        if (modelPath.empty()) {
            return { {}, "GRAS model path is empty" };
        }
        if (modelPath.front() == '/' || modelPath.front() == '\\' ||
            IsDriveAbsolute(modelPath)) {
            return { {}, "GRAS model path is absolute" };
        }

        std::vector<std::string> components;
        std::size_t componentStart = 0;
        for (std::size_t index = 0; index <= modelPath.size(); ++index) {
            const bool separator = index == modelPath.size() ||
                modelPath[index] == '/' || modelPath[index] == '\\';
            if (!separator) {
                continue;
            }
            if (index == componentStart) {
                return { {}, "GRAS model path contains an empty component" };
            }
            const auto component = modelPath.substr(
                componentStart,
                index - componentStart);
            if (component == "." || component == "..") {
                return { {}, "GRAS model path contains traversal" };
            }
            std::string folded;
            folded.reserve(component.size());
            for (const char value : component) {
                const auto byte = static_cast<unsigned char>(value);
                if (IsAsciiControl(byte)) {
                    return {
                        {},
                        "GRAS model path contains a control byte",
                    };
                }
                if (value == ':') {
                    return {
                        {},
                        "GRAS model path contains invalid path syntax",
                    };
                }
                folded.push_back(FoldAscii(value));
            }
            components.push_back(std::move(folded));
            componentStart = index + 1;
        }

        if (components.front() != root) {
            components.insert(components.begin(), std::string(root));
        }
        if (components.size() < 2) {
            return { {}, "GRAS model path has no asset component" };
        }

        std::string normalized;
        for (const auto& component : components) {
            if (!normalized.empty()) {
                normalized.push_back('/');
            }
            normalized += component;
        }
        return { std::move(normalized), {} };
    }

    VirtualAssetPathResult NormalizeGrassModelVirtualPath(
        std::string_view modelPath)
    {
        return NormalizeBelow("meshes", modelPath);
    }

    VirtualAssetPathResult NormalizeTextureVirtualPath(
        std::string_view texturePath)
    {
        return NormalizeBelow("textures", texturePath);
    }

    VirtualAssetPathResult NormalizeDataVirtualPath(std::string_view path)
    {
        std::string first(path.substr(0, path.find_first_of("/\\")));
        std::ranges::transform(first, first.begin(), FoldAscii);
        return NormalizeBelow(first == "textures" || first == "distantlod" || first == "lodsettings" || first == "materials" ? first : "meshes", path);
    }

    AssetSourceCreateResult CreateInMemoryAssetSource(
        std::string sourceName,
        std::vector<MemoryAssetEntry> entries)
    {
        if (const auto error = ValidateSourceName(sourceName); !error.empty()) {
            return { {}, error };
        }
        std::map<std::string, MemoryAssetEntry> indexed;
        for (auto& entry : entries) {
            const auto location = entry.virtualPath;
            const auto normalized = NormalizeDataVirtualPath(
                entry.virtualPath);
            if (!normalized) {
                return {
                    {},
                    "invalid in-memory asset path '" + entry.virtualPath +
                        "': " + normalized.error,
                };
            }
            const auto [existing, inserted] = indexed.emplace(
                normalized.path,
                std::move(entry));
            if (!inserted) {
                return {
                    {},
                        "case-insensitive in-memory asset collision for '" +
                        normalized.path + "' between '" +
                        existing->second.virtualPath + "' and '" + location +
                        "'",
                };
            }
        }
        return {
            std::make_shared<MemoryAssetSource>(
                std::move(sourceName),
                std::move(indexed)),
            {},
        };
    }

    AssetSourceCreateResult CreateLooseDirectoryAssetSource(
        std::string sourceName,
        const std::filesystem::path& root,
        bool textures)
    {
        if (const auto error = ValidateSourceName(sourceName); !error.empty()) {
            return { {}, error };
        }
        std::error_code error;
        if (!std::filesystem::is_directory(root, error) || error) {
            return { {}, "loose asset root is not a readable directory" };
        }

        std::map<std::string, IndexedAsset> indexed;
        std::filesystem::recursive_directory_iterator iterator(root, error);
        const std::filesystem::recursive_directory_iterator end;
        if (error) {
            return { {}, "failed to enumerate loose asset root" };
        }
        while (iterator != end) {
            const auto entryPath = iterator->path();
            const auto relativePath = entryPath.lexically_relative(root);
            auto status = iterator->symlink_status(error);
            if (error) {
                return { {}, "failed to inspect loose asset entry" };
            }
            // Vortex can put mods into Data as links to files. Links to folders
            // are not followed: they can lead in circles.
            if (std::filesystem::is_symlink(status)) {
                status = iterator->status(error);
                error.clear();
                if (std::filesystem::is_directory(status)) {
                    iterator.disable_recursion_pending();
                }
            }
            if (std::filesystem::is_regular_file(status) &&
                       (IsBelow(relativePath, "meshes") ||
                        (textures && (IsBelow(relativePath, "textures") ||
                            IsBelow(relativePath, "distantlod") ||
                            IsBelow(relativePath, "materials") ||
                            IsBelow(relativePath, "lodsettings"))))) {
                const auto location = relativePath.generic_string();
                const auto normalized = NormalizeDataVirtualPath(location);
                if (!normalized) {
                    return {
                        {},
                        "invalid loose asset path '" + location + "': " +
                            normalized.error,
                    };
                }
                const auto [existing, inserted] = indexed.emplace(
                    normalized.path,
                    IndexedAsset{ entryPath, location });
                if (!inserted && !existing->first.starts_with("meshes/")) {
                    // Only the look of the distance: no reason to refuse a mod.
                    if (location < existing->second.location) {
                        existing->second = IndexedAsset{ entryPath, location };
                    }
                } else if (!inserted) {
                    return {
                        {},
                        "case-insensitive loose asset collision for '" +
                            normalized.path + "' between '" +
                            existing->second.location + "' and '" + location +
                            "'",
                    };
                }
            }
            iterator.increment(error);
            if (error) {
                return { {}, "failed while enumerating loose asset root" };
            }
        }

        return {
            std::make_shared<LooseDirectoryAssetSource>(
                std::move(sourceName),
                std::move(indexed)),
            {},
        };
    }

    static AssetReadResult Resolve(
        const VirtualAssetPathResult& normalized,
        std::span<const AssetSourcePtr> orderedSources)
    {
        if (!normalized) {
            return {
                AssetReadStatus::error,
                {},
                {},
                {},
                normalized.error,
            };
        }
        for (const auto& source : orderedSources) {
            if (!source) {
                return {
                    AssetReadStatus::error,
                    normalized.path,
                    {},
                    {},
                    "ordered asset source is null",
                };
            }
            auto result = source->Read(normalized.path);
            if (result.status == AssetReadStatus::found ||
                result.status == AssetReadStatus::error) {
                return result;
            }
            if (result.status != AssetReadStatus::notFound) {
                return {
                    AssetReadStatus::error,
                    normalized.path,
                    {},
                    {},
                    "asset source returned an unknown read status",
                };
            }
        }
        return {
            AssetReadStatus::notFound,
            normalized.path,
            {},
            {},
            {},
        };
    }

    AssetReadResult ResolveGrassModelAsset(
        std::string_view modelPath,
        std::span<const AssetSourcePtr> orderedSources)
    {
        return Resolve(NormalizeGrassModelVirtualPath(modelPath), orderedSources);
    }

    AssetReadResult ResolveTextureAsset(
        std::string_view texturePath,
        std::span<const AssetSourcePtr> orderedSources)
    {
        return Resolve(NormalizeTextureVirtualPath(texturePath), orderedSources);
    }

    AssetReadResult ResolveDataAsset(
        std::string_view path,
        std::span<const AssetSourcePtr> orderedSources)
    {
        return Resolve(NormalizeDataVirtualPath(path), orderedSources);
    }
}
