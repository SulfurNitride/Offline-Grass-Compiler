#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    struct PluginHeader;
    struct PluginSnapshotResult;

    struct PluginRecord
    {
        std::uint32_t type{};
        std::uint32_t formId{};
        std::uint32_t flags{};
        std::size_t dataOffset{};
        std::uint32_t dataSize{};
        std::uint32_t worldspaceFormId{};
        std::uint32_t cellFormId{};
        std::uint32_t cellChildGroupType{};
    };

    struct PluginIndex
    {
        std::vector<PluginRecord> records;
        std::size_t groupCount{};
        std::size_t maximumGroupDepth{};
    };

    struct PluginScanResult
    {
        PluginIndex index;
        std::string error;
        std::size_t errorOffset{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty();
        }
    };

    enum class PluginFormat : std::uint8_t
    {
        tes4,  // Oblivion: record and group headers of 20 bytes
        tes5,  // Fallout 3, New Vegas and Skyrim: 24 bytes
    };

    [[nodiscard]] PluginScanResult ScanPlugin(
        std::span<const std::byte> bytes, PluginFormat format = PluginFormat::tes5);

    // A successful scan/header decode produces the only production object
    // that joins plugin bytes, their decoded index, and their load-order
    // header. The owned bytes and all observable state are immutable through
    // this API; callers cannot replace one component independently.
    class ScannedPluginSnapshot final
    {
    public:
        ScannedPluginSnapshot(const ScannedPluginSnapshot&) = delete;
        ScannedPluginSnapshot& operator=(const ScannedPluginSnapshot&) = delete;
        ScannedPluginSnapshot(ScannedPluginSnapshot&&) noexcept;
        ScannedPluginSnapshot& operator=(ScannedPluginSnapshot&&) noexcept;
        ~ScannedPluginSnapshot();

        [[nodiscard]] std::span<const std::byte> Bytes() const noexcept;
        [[nodiscard]] const PluginIndex& Index() const noexcept;
        [[nodiscard]] const PluginHeader& Header() const noexcept;
        [[nodiscard]] std::string_view Sha256() const noexcept;

    private:
        ScannedPluginSnapshot(
            std::vector<std::byte>&& bytes,
            PluginIndex&& index,
            std::unique_ptr<PluginHeader>&& header,
            std::string&& sha256);

        friend PluginSnapshotResult ScanPluginSnapshot(
            std::vector<std::byte> bytes,
            std::string pluginName);

        std::vector<std::byte> bytes_;
        PluginIndex index_;
        std::unique_ptr<PluginHeader> header_;
        std::string sha256_;
    };

    struct PluginSnapshotResult
    {
        std::optional<ScannedPluginSnapshot> value;
        std::string error;
        std::size_t errorOffset{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return value.has_value() && error.empty();
        }
    };

    // Takes ownership of bytes. A failed scan or header decode returns no
    // snapshot, so no caller can retain a partial or cross-bound state.
    [[nodiscard]] PluginSnapshotResult ScanPluginSnapshot(
        std::vector<std::byte> bytes,
        std::string pluginName);

    [[nodiscard]] std::string FourCC(std::uint32_t value);
}
