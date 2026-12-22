#include "ogc/records/PluginScanner.h"

#include "ogc/settings/GrassSettings.h"
#include "ogc/records/LoadOrder.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <stdexcept>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::size_t kMaximumGroupDepth = 64;
        constexpr std::uint32_t kGroupType = 0x50555247u;

        std::uint32_t ReadU32(
            std::span<const std::byte> bytes,
            std::size_t offset) noexcept
        {
            std::uint32_t value{};
            std::memcpy(&value, bytes.data() + offset, sizeof(value));
            return value;
        }

        bool AddWithoutOverflow(
            std::size_t left,
            std::size_t right,
            std::size_t& result) noexcept
        {
            if (left > std::numeric_limits<std::size_t>::max() - right) {
                return false;
            }
            result = left + right;
            return true;
        }

        bool ScanRange(
            std::span<const std::byte> bytes,
            std::size_t begin,
            std::size_t end,
            std::size_t headerSize,
            std::size_t depth,
            std::uint32_t worldspaceFormId,
            std::uint32_t cellFormId,
            std::uint32_t cellChildGroupType,
            PluginScanResult& result)
        {
            if (depth > kMaximumGroupDepth) {
                result.error = "group nesting exceeds safety limit";
                result.errorOffset = begin;
                return false;
            }
            result.index.maximumGroupDepth =
                (std::max)(result.index.maximumGroupDepth, depth);

            auto cursor = begin;
            while (cursor < end) {
                std::size_t headerEnd{};
                if (!AddWithoutOverflow(cursor, headerSize, headerEnd) ||
                    headerEnd > end) {
                    result.error = "truncated record or group header";
                    result.errorOffset = cursor;
                    return false;
                }

                const auto type = ReadU32(bytes, cursor);
                const auto size = ReadU32(bytes, cursor + 4);
                std::size_t itemEnd{};
                if (type == kGroupType) {
                    if (size < headerSize ||
                        !AddWithoutOverflow(cursor, size, itemEnd) ||
                        itemEnd > end) {
                        result.error = "invalid group size";
                        result.errorOffset = cursor;
                        return false;
                    }
                    ++result.index.groupCount;
                    const auto label = ReadU32(bytes, cursor + 8);
                    const auto groupType = ReadU32(bytes, cursor + 12);
                    auto childWorldspace = worldspaceFormId;
                    auto childCell = cellFormId;
                    auto childCellGroupType = cellChildGroupType;
                    if (groupType == 1) {
                        childWorldspace = label;
                        childCell = 0;
                        childCellGroupType = 0;
                    } else if (groupType == 6) {
                        childCell = label;
                        childCellGroupType = 0;
                    } else if (
                        groupType == 8 || groupType == 9 ||
                        groupType == 10) {
                        childCell = label;
                        childCellGroupType = groupType;
                    }
                    if (!ScanRange(
                            bytes,
                            headerEnd,
                            itemEnd,
                            headerSize,
                            depth + 1,
                            childWorldspace,
                            childCell,
                            childCellGroupType,
                            result)) {
                        return false;
                    }
                } else {
                    if (!AddWithoutOverflow(headerEnd, size, itemEnd) ||
                        itemEnd > end) {
                        result.error = "record payload exceeds containing range";
                        result.errorOffset = cursor;
                        return false;
                    }
                    result.index.records.push_back(PluginRecord{
                        type,
                        ReadU32(bytes, cursor + 12),
                        ReadU32(bytes, cursor + 8),
                        headerEnd,
                        size,
                        worldspaceFormId,
                        cellFormId,
                        cellChildGroupType,
                    });
                }
                cursor = itemEnd;
            }
            return true;
        }
    }

    PluginScanResult ScanPlugin(std::span<const std::byte> bytes, PluginFormat format)
    {
        PluginScanResult result{};
        if (bytes.empty()) {
            result.error = "plugin is empty";
            return result;
        }
        ScanRange(bytes, 0, bytes.size(), format == PluginFormat::tes4 ? 20 : 24,
            0, 0, 0, 0, result);
        return result;
    }

    ScannedPluginSnapshot::ScannedPluginSnapshot(
        std::vector<std::byte>&& bytes,
        PluginIndex&& index,
        std::unique_ptr<PluginHeader>&& header,
        std::string&& sha256) :
        bytes_(std::move(bytes)),
        index_(std::move(index)),
        header_(std::move(header)),
        sha256_(std::move(sha256))
    {}

    ScannedPluginSnapshot::ScannedPluginSnapshot(
        ScannedPluginSnapshot&&) noexcept = default;

    ScannedPluginSnapshot& ScannedPluginSnapshot::operator=(
        ScannedPluginSnapshot&&) noexcept = default;

    ScannedPluginSnapshot::~ScannedPluginSnapshot() = default;

    std::span<const std::byte> ScannedPluginSnapshot::Bytes() const noexcept
    {
        return bytes_;
    }

    const PluginIndex& ScannedPluginSnapshot::Index() const noexcept
    {
        return index_;
    }

    const PluginHeader& ScannedPluginSnapshot::Header() const noexcept
    {
        return *header_;
    }

    std::string_view ScannedPluginSnapshot::Sha256() const noexcept
    {
        return sha256_;
    }

    PluginSnapshotResult ScanPluginSnapshot(
        std::vector<std::byte> bytes,
        std::string pluginName)
    {
        PluginSnapshotResult result;
        auto scan = ScanPlugin(bytes);
        if (!scan) {
            result.error = scan.error;
            result.errorOffset = scan.errorOffset;
            return result;
        }
        auto header = DecodePluginHeader(
            bytes, scan.index, std::move(pluginName));
        if (!header) {
            result.error = header.error;
            return result;
        }
        try {
            auto ownedHeader = std::make_unique<PluginHeader>(
                std::move(header.value));
            auto digest = ComputeSha256(bytes);
            ScannedPluginSnapshot snapshot(
                std::move(bytes),
                std::move(scan.index),
                std::move(ownedHeader),
                std::move(digest));
            result.value.emplace(std::move(snapshot));
            return result;
        } catch (const std::bad_alloc&) {
            result.error = "scanned plugin snapshot allocation failed";
            return result;
        } catch (const std::length_error&) {
            result.error = "scanned plugin snapshot length limit failed";
            return result;
        }
    }

    std::string FourCC(std::uint32_t value)
    {
        std::array<char, 4> characters{};
        std::memcpy(characters.data(), &value, characters.size());
        for (auto& character : characters) {
            const auto byte = static_cast<unsigned char>(character);
            if (byte < 0x20u || byte > 0x7Eu) {
                character = '?';
            }
        }
        return std::string(characters.data(), characters.size());
    }
}
