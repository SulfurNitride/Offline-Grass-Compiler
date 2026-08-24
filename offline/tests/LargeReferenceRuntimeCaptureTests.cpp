#include "ogc/LargeReferenceRuntimeCapture.h"

#include <array>
#include <cstdint>
#include <iostream>
#include <string>

namespace
{
    int failures = 0;

    void Require(bool condition, const char* expression, int line)
    {
        if (!condition) {
            std::cerr << "FAIL line " << line << ": " << expression << '\n';
            ++failures;
        }
    }

#define REQUIRE(condition) Require((condition), #condition, __LINE__)

    std::string Hash(char digit)
    {
        return std::string(64u, digit);
    }

    ogc::RuntimeLargeReferenceCaptureInput ValidInput()
    {
        ogc::RuntimeLargeReferenceCaptureInput input;
        input.runtime = "1.6.1170.0";
        input.executableSha256 = Hash('a');
        input.addressLibrarySha256 = Hash('b');
        input.pluginSha256 = Hash('c');
        input.caseId = "stock-solitude";
        input.worldspaceFormId = ogc::kSolitudeWorldspaceFormId;
        input.maps.full = {
            ogc::RuntimeFullMapBucket{
                { 4, -12 },
                { 0x0000003Cu, 0x0000003Du },
                0u,
                true },
            ogc::RuntimeFullMapBucket{
                { -14, 25 },
                { 0x00037EF1u },
                1u,
                true },
        };
        input.maps.reverse = {
            ogc::RuntimeReverseMapEntry{ 0x0000003Cu, { -14, 25 }, 0u, true },
            ogc::RuntimeReverseMapEntry{ 0x0000003Du, { 4, -12 }, 1u, true },
            ogc::RuntimeReverseMapEntry{ 0x00037EF1u, { -14, 25 }, 2u, true },
        };
        input.maps.filtered = {
            ogc::RuntimeFilteredMapBucket{
                { -14, 25 },
                { 0x00037EF1u },
                0u,
                true },
        };
        return input;
    }
}

int main()
{
    const auto input = ValidInput();
    const auto ready = ogc::SerializeLargeReferenceRuntimeCapture(
        input,
        "1.6.1170.0",
        ogc::kSolitudeWorldspaceFormId);
    REQUIRE(static_cast<bool>(ready));
    REQUIRE(ready.json.find("\"iteration\"") != std::string::npos);
    REQUIRE(ready.json.find("\"canonical\"") != std::string::npos);
    REQUIRE(ready.json.find(
                "\"phase\":\"kDataLoaded-read-only-before-cell-attachment\"") !=
        std::string::npos);
    REQUIRE(ready.json.find("\"worldspace_form_id\":\"00037EDF\"") !=
        std::string::npos);
    REQUIRE(ready.json.find("\"form_ids\":[60,61]") !=
        std::string::npos);
    REQUIRE(ready.json.find(
                "\"full\":{\"iteration\":[{\"cell\":[4,-12]") !=
        std::string::npos);
    REQUIRE(ready.json.find(
                "\"full\":{\"iteration\":[{\"cell\":[4,-12],\"form_ids\":[60,61],\"iteration\":0") !=
        std::string::npos);
    REQUIRE(ready.json.find(
                "\"canonical\":[{\"cell\":[-14,25]") !=
        std::string::npos);

    auto identity = input;
    identity.executableSha256[0] = 'A';
    const auto identityResult =
        ogc::SerializeLargeReferenceRuntimeCapture(
            identity,
            "1.6.1170.0",
            ogc::kSolitudeWorldspaceFormId);
    REQUIRE(identityResult.status ==
        ogc::RuntimeLargeReferenceCaptureStatus::identityMismatch);
    REQUIRE(identityResult.json.empty());

    auto unknownCase = input;
    unknownCase.caseId = "private-case";
    const auto unknownCaseResult =
        ogc::SerializeLargeReferenceRuntimeCapture(
            unknownCase,
            "1.6.1170.0",
            ogc::kSolitudeWorldspaceFormId);
    REQUIRE(unknownCaseResult.status ==
        ogc::RuntimeLargeReferenceCaptureStatus::identityMismatch);

    auto worldspace = input;
    worldspace.worldspaceFormId = 0x12345678u;
    const auto worldspaceResult =
        ogc::SerializeLargeReferenceRuntimeCapture(
            worldspace,
            "1.6.1170.0",
            ogc::kSolitudeWorldspaceFormId);
    REQUIRE(worldspaceResult.status ==
        ogc::RuntimeLargeReferenceCaptureStatus::identityMismatch);

    auto unreadable = input;
    unreadable.maps.full.front().readable = false;
    const auto unreadableResult =
        ogc::SerializeLargeReferenceRuntimeCapture(
            unreadable,
            "1.6.1170.0",
            ogc::kSolitudeWorldspaceFormId);
    REQUIRE(unreadableResult.status ==
        ogc::RuntimeLargeReferenceCaptureStatus::unreadable);

    auto duplicateCell = input;
    duplicateCell.maps.full.push_back(duplicateCell.maps.full.front());
    const auto duplicateCellResult =
        ogc::SerializeLargeReferenceRuntimeCapture(
            duplicateCell,
            "1.6.1170.0",
            ogc::kSolitudeWorldspaceFormId);
    REQUIRE(duplicateCellResult.status ==
        ogc::RuntimeLargeReferenceCaptureStatus::malformed);

    auto duplicateFormId = input;
    duplicateFormId.maps.reverse.push_back(duplicateFormId.maps.reverse.front());
    const auto duplicateFormIdResult =
        ogc::SerializeLargeReferenceRuntimeCapture(
            duplicateFormId,
            "1.6.1170.0",
            ogc::kSolitudeWorldspaceFormId);
    REQUIRE(duplicateFormIdResult.status ==
        ogc::RuntimeLargeReferenceCaptureStatus::malformed);

    auto capped = input;
    ogc::RuntimeLargeReferenceCaptureLimits limits;
    limits.maximumFullBuckets = 1u;
    const auto cappedResult = ogc::SerializeLargeReferenceRuntimeCapture(
        capped,
        "1.6.1170.0",
        ogc::kSolitudeWorldspaceFormId,
        limits);
    REQUIRE(cappedResult.status ==
        ogc::RuntimeLargeReferenceCaptureStatus::resourceLimit);

    auto totalCapped = input;
    limits = {};
    limits.maximumFormIds = 5u;
    const auto totalCappedResult = ogc::SerializeLargeReferenceRuntimeCapture(
        totalCapped,
        "1.6.1170.0",
        ogc::kSolitudeWorldspaceFormId,
        limits);
    REQUIRE(totalCappedResult.status ==
        ogc::RuntimeLargeReferenceCaptureStatus::resourceLimit);

    auto oversized = input;
    limits = {};
    limits.maximumJsonBytes = 32u;
    const auto oversizedResult = ogc::SerializeLargeReferenceRuntimeCapture(
        oversized,
        "1.6.1170.0",
        ogc::kSolitudeWorldspaceFormId,
        limits);
    REQUIRE(oversizedResult.status ==
        ogc::RuntimeLargeReferenceCaptureStatus::resourceLimit);
    REQUIRE(oversizedResult.json.empty());

    if (failures != 0) {
        return 1;
    }
    std::cout << "LargeReferenceRuntimeCaptureTests: all tests passed\n";
    return 0;
}
