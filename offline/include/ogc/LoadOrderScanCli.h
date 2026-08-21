#pragma once

#include "ogc/LargeReferenceAuditJson.h"

#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    enum class LoadOrderScanCliStatus
    {
        ready,
        help,
        version,
        invalidInput,
        allocationFailure,
    };

    struct LoadOrderScanCliOptions
    {
        std::vector<std::filesystem::path> pluginPaths;
        std::filesystem::path privateLargeReferenceAudit;
    };

    struct LoadOrderScanCliParseResult
    {
        LoadOrderScanCliStatus status{
            LoadOrderScanCliStatus::invalidInput };
        LoadOrderScanCliOptions options;
        std::string error;
        std::size_t errorArgumentIndex{};

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == LoadOrderScanCliStatus::ready;
        }
    };

    [[nodiscard]] LoadOrderScanCliParseResult ParseLoadOrderScanCliArguments(
        std::span<const std::string_view> arguments);
    [[nodiscard]] LoadOrderScanCliParseResult ParseLoadOrderScanCliArguments(
        int argc,
        char* const* argv);
    [[nodiscard]] std::string LoadOrderScanCliHelpText();
    [[nodiscard]] std::string LoadOrderScanCliVersionText();

    // This is the CLI's transactional handoff: serialization failure is
    // reported without invoking the private-file writer.
    [[nodiscard]] bool WriteLargeReferenceAuditJsonl(
        const LargeReferenceAuditJsonResult& serialized,
        const std::filesystem::path& destination,
        std::string& error);
}
