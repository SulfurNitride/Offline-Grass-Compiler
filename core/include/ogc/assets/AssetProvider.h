#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    struct VirtualAssetPathResult
    {
        std::string path;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty();
        }
    };

    enum class AssetSourceKind : std::uint8_t
    {
        inMemory,
        looseFile,
        bsaArchive,
    };

    struct AssetProvenance
    {
        AssetSourceKind kind{};
        std::string sourceName;
        std::string location;
    };

    enum class AssetReadStatus : std::uint8_t
    {
        found,
        notFound,
        error,
    };

    struct AssetReadResult
    {
        AssetReadStatus status{ AssetReadStatus::notFound };
        std::string virtualPath;
        std::vector<std::byte> bytes;
        AssetProvenance provenance;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == AssetReadStatus::found;
        }
    };

    class AssetSource
    {
    public:
        virtual ~AssetSource() = default;

        // virtualPath must be the canonical output of
        // NormalizeGrassModelVirtualPath.
        [[nodiscard]] virtual AssetReadResult Read(
            std::string_view virtualPath) const = 0;
    };

    using AssetSourcePtr = std::shared_ptr<const AssetSource>;

    struct MemoryAssetEntry
    {
        std::string virtualPath;
        std::vector<std::byte> bytes;
    };

    struct AssetSourceCreateResult
    {
        AssetSourcePtr source;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty() && source != nullptr;
        }
    };

    [[nodiscard]] VirtualAssetPathResult NormalizeGrassModelVirtualPath(
        std::string_view modelPath);

    // The same for a texture: below `textures`, whether or not the path says so.
    [[nodiscard]] VirtualAssetPathResult NormalizeTextureVirtualPath(
        std::string_view texturePath);

    // Of a file named from the Data folder: a texture, a list of distant objects
    // (`distantlod`, `lodsettings`), a material (`materials`), or else a model.
    [[nodiscard]] VirtualAssetPathResult NormalizeDataVirtualPath(
        std::string_view path);

    [[nodiscard]] AssetSourceCreateResult CreateInMemoryAssetSource(
        std::string sourceName,
        std::vector<MemoryAssetEntry> entries);

    // The loose root is a Data-style directory. Only files below its direct
    // `meshes` child, and with `textures` that child, `distantlod`, `lodsettings` and `materials` too, are indexed. Directory symlinks and file symlinks are not
    // followed. Callers should keep the selected root stable while it is used.
    [[nodiscard]] AssetSourceCreateResult CreateLooseDirectoryAssetSource(
        std::string sourceName,
        const std::filesystem::path& root,
        bool textures = false);

    // Reads named mesh entries from a Skyrim Special Edition BSA version 105.
    // Compressed entries require the optional, pinned liblz4 dependency; an
    // otherwise valid archive can still be indexed without it and returns an
    // explicit error only if the winning entry is compressed.
    [[nodiscard]] AssetSourceCreateResult CreateSseBsaAssetSource(
        std::string sourceName,
        const std::filesystem::path& archivePath,
        std::size_t maximumAssetBytes = 256u * 1024u * 1024u);

    // BSA version 104 with zlib: Fallout 3, New Vegas.
    [[nodiscard]] AssetSourceCreateResult CreateFalloutBsaAssetSource(
        std::string sourceName,
        const std::filesystem::path& archivePath,
        std::size_t maximumAssetBytes = 256u * 1024u * 1024u,
        bool textures = false);
    // BSA version 103 with zlib: Oblivion.
    [[nodiscard]] AssetSourceCreateResult CreateOblivionBsaAssetSource(
        std::string sourceName,
        const std::filesystem::path& archivePath,
        std::size_t maximumAssetBytes = 256u * 1024u * 1024u,
        bool textures = false);
    // Fallout 4's BA2, versions 1, 7 and 8: the meshes. With `textures` also those, as DDS
    // files whose levels start at 1024 pixels, for that is all the distance needs, and
    // `lodsettings` and `materials`. Without, an archive with textures opens and is empty.
    [[nodiscard]] AssetSourceCreateResult CreateBa2AssetSource(
        std::string sourceName,
        const std::filesystem::path& archivePath,
        std::size_t maximumAssetBytes = 256u * 1024u * 1024u,
        bool textures = false);
    [[nodiscard]] bool IsSseBsaLz4FrameSupported() noexcept;

    // Sources are queried in span order; the first found asset wins. A source
    // error is terminal and is never mistaken for a miss in a lower layer.
    [[nodiscard]] AssetReadResult ResolveGrassModelAsset(
        std::string_view modelPath,
        std::span<const AssetSourcePtr> orderedSources);
    [[nodiscard]] AssetReadResult ResolveTextureAsset(
        std::string_view texturePath,
        std::span<const AssetSourcePtr> orderedSources);
    [[nodiscard]] AssetReadResult ResolveDataAsset(
        std::string_view path,
        std::span<const AssetSourcePtr> orderedSources);
}
