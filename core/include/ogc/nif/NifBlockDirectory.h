#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    // A block reference that names no block.
    inline constexpr std::uint32_t kNifNoReference = 0xFFFFFFFFu;

    struct NifBlockDirectoryResult;

    // Whether a file's user and stream version are the caller's game's.
    using NifVersionCheck = bool (*)(
        std::uint32_t userVersion, std::uint32_t streamVersion);

    enum class NifBlockDirectoryStatus : std::uint8_t
    {
        ready,
        truncated,
        invalidHeader,
        unsupportedVersion,
        unsupportedEndian,
        invalidBethesdaHeader,
        invalidBlockCount,
        invalidBlockTypeTable,
        invalidBlockTypeIndex,
        invalidBlockSizeTable,
        invalidStringTable,
        invalidGroupTable,
        invalidBlockExtent,
        invalidFooter,
    };

    struct NifBlockExtent
    {
        std::uint16_t typeIndex{};
        std::size_t dataOffset{};
        std::uint32_t dataSize{};
    };

    struct NifBlockView
    {
        std::uint32_t index{};
        std::uint16_t typeIndex{};
        std::string_view type;
        std::size_t dataOffset{};
        std::span<const std::byte> bytes;
    };

    // Parser-neutral canonical SSE directory. The directory owns its metadata
    // but not source bytes. Block views remain valid only while the exact input
    // byte storage passed to DecodeSseNifBlockDirectory remains alive and
    // unmoved.
    class NifBlockDirectory
    {
    public:
        [[nodiscard]] std::span<const std::string> BlockTypes() const noexcept;
        [[nodiscard]] std::span<const std::string> Strings() const noexcept;
        [[nodiscard]] std::span<const NifBlockExtent> Blocks() const noexcept;
        [[nodiscard]] std::span<const std::uint32_t> GroupSizes() const noexcept;
        [[nodiscard]] std::span<const std::uint32_t> RootIndices() const noexcept;
        [[nodiscard]] std::optional<NifBlockView> Block(
            std::size_t index) const noexcept;
        [[nodiscard]] std::size_t StringCount() const noexcept;
        [[nodiscard]] std::uint32_t MaximumStringLength() const noexcept;
        [[nodiscard]] std::size_t InputSize() const noexcept;
        // As in the file: 20.0.0.5 is 0x14000005.
        [[nodiscard]] std::uint32_t FileVersion() const noexcept { return fileVersion_; }

    private:
        friend struct NifBlockDirectoryResult;
        friend NifBlockDirectoryResult DecodeSseNifBlockDirectory(
            std::span<const std::byte> bytes);
        friend NifBlockDirectoryResult DecodeSkyrimNifBlockDirectory(
            std::span<const std::byte> bytes,
            bool allowLegacyStream83,
            std::uint32_t& streamVersionOut);
        friend NifBlockDirectoryResult DecodeNifBlockDirectory(
            std::span<const std::byte> bytes,
            NifVersionCheck accepted,
            std::uint32_t& streamVersionOut);

        friend NifBlockDirectoryResult DecodeOblivionNifBlockDirectory(
            std::span<const std::byte> bytes);

        std::span<const std::byte> source_;
        std::uint32_t fileVersion_{ 0x14020007u };
        std::vector<std::string> blockTypes_;
        std::vector<std::string> strings_;
        std::vector<NifBlockExtent> blocks_;
        std::vector<std::uint32_t> groupSizes_;
        std::vector<std::uint32_t> rootIndices_;
        std::uint32_t maximumStringLength_{};
    };

    struct NifBlockDirectoryResult
    {
        NifBlockDirectoryStatus status{ NifBlockDirectoryStatus::invalidHeader };
        NifBlockDirectory directory;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NifBlockDirectoryStatus::ready;
        }
    };

    // Accepts only canonical little-endian Skyrim SE NIF 20.2.0.7, user
    // version 12, stream version 100. It validates framing and returns exact
    // block spans without interpreting any NiAVObject, geometry, or bhk payload.
    [[nodiscard]] NifBlockDirectoryResult DecodeSseNifBlockDirectory(
        std::span<const std::byte> bytes);

    // The same framing, optionally also accepting Skyrim LE stream 83 (same
    // file and user version; block bodies differ). Reports the stream.
    [[nodiscard]] NifBlockDirectoryResult DecodeSkyrimNifBlockDirectory(
        std::span<const std::byte> bytes,
        bool allowLegacyStream83,
        std::uint32_t& streamVersionOut);

    // Any NIF 20.2.0.7 whose versions `accepted` takes.
    [[nodiscard]] NifBlockDirectoryResult DecodeNifBlockDirectory(
        std::span<const std::byte> bytes,
        NifVersionCheck accepted,
        std::uint32_t& streamVersionOut);

    // Fallout 3 and New Vegas: user 11, streams up to 34.
    [[nodiscard]] NifBlockDirectoryResult DecodeFalloutNifBlockDirectory(
        std::span<const std::byte> bytes);

    // Fallout 4: user 12, stream 130.
    [[nodiscard]] NifBlockDirectoryResult DecodeFallout4NifBlockDirectory(
        std::span<const std::byte> bytes);

    // Oblivion: 10.0.1.0 to 20.0.0.5. Names are in the blocks: Strings() is empty.
    [[nodiscard]] NifBlockDirectoryResult DecodeOblivionNifBlockDirectory(
        std::span<const std::byte> bytes);
}
