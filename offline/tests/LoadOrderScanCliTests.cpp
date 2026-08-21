#include "ogc/LoadOrderScanCli.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::fprintf(stderr, "FAILED: %s\n", message);
            std::exit(EXIT_FAILURE);
        }
    }

    ogc::LoadOrderScanCliParseResult Parse(
        std::initializer_list<std::string_view> values)
    {
        return ogc::ParseLoadOrderScanCliArguments(
            std::span<const std::string_view>(values.begin(), values.size()));
    }
}

int main()
{
    const auto ready = Parse({
        "--private-large-reference-audit=/trusted/audit.jsonl",
        "base.esm",
        "patch.esp",
    });
    Require(
        ready && ready.options.pluginPaths.size() == 2u &&
            ready.options.privateLargeReferenceAudit ==
                "/trusted/audit.jsonl",
        "parser accepts equals private audit and explicit plugins");

    const auto separated = Parse({
        "--private-large-reference-audit",
        "/trusted/audit.jsonl",
        "--",
        "--plugin-looking.esm",
    });
    Require(
        separated && separated.options.pluginPaths.size() == 1u &&
            separated.options.pluginPaths.front() == "--plugin-looking.esm",
        "parser honors option terminator for plugin names");

    Require(
        Parse({ "--help", "missing.esm" }).status ==
            ogc::LoadOrderScanCliStatus::help,
        "help is a control result without plugin I/O");
    Require(
        Parse({ "--version" }).status ==
            ogc::LoadOrderScanCliStatus::version,
        "version is a control result");
    Require(
        Parse({ "--unknown", "base.esm" }).status ==
            ogc::LoadOrderScanCliStatus::invalidInput,
        "unknown option rejected");
    Require(
        Parse({ "--private-large-reference-audit" }).status ==
            ogc::LoadOrderScanCliStatus::invalidInput,
        "missing private path rejected");
    Require(
        Parse({ "--private-large-reference-audit", "/a", "--private-large-reference-audit", "/b", "a.esm" }).status ==
            ogc::LoadOrderScanCliStatus::invalidInput,
        "duplicate private option rejected");
    Require(
        Parse({ "--private-large-reference-audit=", "a.esm" }).status ==
            ogc::LoadOrderScanCliStatus::invalidInput,
        "empty equals private path rejected");
    Require(
        Parse({}).status == ogc::LoadOrderScanCliStatus::invalidInput,
        "empty command rejected");
    const auto help = ogc::LoadOrderScanCliHelpText();
    Require(
        help.find("trusted directory") != std::string::npos &&
            help.find("512 MiB") != std::string::npos,
        "help exposes trust and file bounds");

    const auto destination = std::filesystem::temp_directory_path() /
        "ogc-load-order-scan-serialization-failure.jsonl";
    std::error_code cleanupError;
    std::filesystem::remove(destination, cleanupError);
    {
        std::ofstream old(destination, std::ios::binary);
        Require(static_cast<bool>(old), "create serializer preservation target");
        old << "old-content\n";
    }
    ogc::LargeReferenceAuditJsonResult failedSerialization;
    failedSerialization.status =
        ogc::LargeReferenceAuditJsonStatus::resourceLimit;
    failedSerialization.error = "synthetic serialization failure";
    std::string writeError;
    Require(
        !ogc::WriteLargeReferenceAuditJsonl(
            failedSerialization, destination, writeError) &&
            writeError.empty(),
        "CLI output handoff rejects failed serialization without allocating an error");
    std::ifstream preserved(destination, std::ios::binary);
    const std::string preservedText(
        std::istreambuf_iterator<char>(preserved), {});
    Require(
        preservedText == "old-content\n",
        "failed CLI serialization preserves destination without replacement");
    std::filesystem::remove(destination, cleanupError);
    std::cout << "LoadOrderScanCliTests: all tests passed\n";
}
