#include "ogc/LoadOrderScanCli.h"

#include "ogc/PrivateOutput.h"

#include <new>
#include <stdexcept>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr std::string_view kPrivateOption =
            "--private-large-reference-audit";
        constexpr std::string_view kUsage =
            "Usage: offline_load_order_scan [OPTIONS] PLUGIN...\n"
            "\n"
            "Options:\n"
            "  -h, --help                         Show this help and exit.\n"
            "      --version                      Show the scanner version and exit.\n"
            "      --private-large-reference-audit PATH\n"
            "                                      Write opt-in audit JSONL atomically.\n"
            "\n"
            "Options must precede plugin paths. Use -- before plugin paths whose\n"
            "names begin with '-'. The private audit path must be in a caller-\n"
            "controlled trusted directory; atomic replacement does not claim\n"
            "post-create namespace-race protection. Plugin files are bounded to\n"
            "512 MiB each and 1 GiB in aggregate.\n";

        LoadOrderScanCliParseResult Failure(
            LoadOrderScanCliStatus status,
            std::size_t index,
            std::string message)
        {
            LoadOrderScanCliParseResult result;
            result.status = status;
            result.errorArgumentIndex = index;
            result.error = std::move(message);
            return result;
        }

        LoadOrderScanCliParseResult Invalid(
            std::size_t index,
            std::string message)
        {
            return Failure(
                LoadOrderScanCliStatus::invalidInput,
                index,
                std::move(message));
        }
    }

    LoadOrderScanCliParseResult ParseLoadOrderScanCliArguments(
        std::span<const std::string_view> arguments)
    {
        try {
            LoadOrderScanCliParseResult result;
            result.status = LoadOrderScanCliStatus::ready;
            bool pluginMode = false;
            bool endOptions = false;
            for (std::size_t index = 0u; index < arguments.size();) {
                const auto argument = arguments[index];
                if (!pluginMode && !endOptions &&
                    (argument == "-h" || argument == "--help")) {
                    result.status = LoadOrderScanCliStatus::help;
                    return result;
                }
                if (!pluginMode && !endOptions && argument == "--version") {
                    result.status = LoadOrderScanCliStatus::version;
                    return result;
                }
                if (!pluginMode && !endOptions && argument == "--") {
                    endOptions = true;
                    ++index;
                    continue;
                }
                if (!pluginMode && !endOptions &&
                    (argument == kPrivateOption ||
                     argument.starts_with(std::string(kPrivateOption) + "="))) {
                    if (!result.options.privateLargeReferenceAudit.empty()) {
                        return Invalid(index, "duplicate --private-large-reference-audit");
                    }
                    std::string_view value;
                    if (argument == kPrivateOption) {
                        if (index + 1u >= arguments.size() ||
                            arguments[index + 1u].empty()) {
                            return Invalid(
                                index,
                                "--private-large-reference-audit requires a path");
                        }
                        value = arguments[index + 1u];
                        index += 2u;
                    } else {
                        value = argument.substr(kPrivateOption.size() + 1u);
                        if (value.empty()) {
                            return Invalid(
                                index,
                                "--private-large-reference-audit requires a path");
                        }
                        ++index;
                    }
                    result.options.privateLargeReferenceAudit = value;
                    continue;
                }
                if (!pluginMode && !endOptions && argument.starts_with("-")) {
                    return Invalid(
                        index,
                        "unknown or misplaced option: " + std::string(argument));
                }
                pluginMode = true;
                if (argument.empty()) {
                    return Invalid(index, "plugin path must not be empty");
                }
                result.options.pluginPaths.emplace_back(argument);
                ++index;
            }
            if (result.options.pluginPaths.empty()) {
                return Invalid(arguments.size(), "at least one plugin is required");
            }
            return result;
        } catch (const std::bad_alloc&) {
            LoadOrderScanCliParseResult result;
            result.status = LoadOrderScanCliStatus::allocationFailure;
            return result;
        } catch (const std::length_error&) {
            LoadOrderScanCliParseResult result;
            result.status = LoadOrderScanCliStatus::allocationFailure;
            return result;
        }
    }

    LoadOrderScanCliParseResult ParseLoadOrderScanCliArguments(
        int argc,
        char* const* argv)
    {
        try {
            if (argc < 0 || (argc > 0 && argv == nullptr)) {
                return Invalid(0u, "invalid argv input");
            }
            std::vector<std::string_view> arguments;
            if (argc > 1) {
                arguments.reserve(static_cast<std::size_t>(argc - 1));
            }
            for (int index = 1; index < argc; ++index) {
                if (argv[index] == nullptr) {
                    return Invalid(
                        static_cast<std::size_t>(index),
                        "invalid null argv entry");
                }
                arguments.emplace_back(argv[index]);
            }
            return ParseLoadOrderScanCliArguments(arguments);
        } catch (const std::bad_alloc&) {
            LoadOrderScanCliParseResult result;
            result.status = LoadOrderScanCliStatus::allocationFailure;
            return result;
        } catch (const std::length_error&) {
            LoadOrderScanCliParseResult result;
            result.status = LoadOrderScanCliStatus::allocationFailure;
            return result;
        }
    }

    std::string LoadOrderScanCliHelpText()
    {
        return "OfflineGrassCore " + std::string(OGC_VERSION) + "\n\n" +
            std::string(kUsage);
    }

    std::string LoadOrderScanCliVersionText()
    {
        return "OfflineGrassCore " + std::string(OGC_VERSION) + "\n";
    }

    bool WriteLargeReferenceAuditJsonl(
        const LargeReferenceAuditJsonResult& serialized,
        const std::filesystem::path& destination,
        std::string& error)
    {
        if (!serialized) {
            error.clear();
            return false;
        }
        return WriteAtomicPrivateFile(destination, serialized.json, error);
    }
}
