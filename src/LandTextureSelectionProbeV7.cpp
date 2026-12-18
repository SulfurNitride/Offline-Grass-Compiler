#include "LandTextureSelectionProbe.h"
#include "NestedLandTextureContentProvenance.h"
#include "NestedLandTextureProvenance.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <limits>
#include <new>
#include <string>
#include <string_view>

namespace grass_oracle
{
    namespace
    {
        constexpr std::string_view kMode = "land-texture-v7";
        constexpr std::string_view kContract =
            "ogc-land-texture-selection-staging-v7";
        constexpr std::string_view kObservationEvent =
            "land-texture-observation-v7";
        constexpr std::string_view kTerminalEvent =
            "land-texture-observation-terminal-v7";
        // This is the v6 experiment's stable output label. The actual module
        // version is validated globally by Plugin.cpp before this mode is
        // dispatched; it is not an environment-supplied runtime assertion.
        constexpr std::string_view kRuntimeTarget =
            "future-authorized-skyrim-runtime";
        constexpr std::string_view kManifestSha256 =
            "7bd68b1e1fb62e8213acee417716e0128080a6034d6fa0fa62a83fe66cb86f57";
        constexpr std::string_view kArtifactId =
            "ogc-land-texture-selection-probe-v7";
        constexpr std::string_view kArtifactSha256 =
            "833f21c193e5ed789583a9e80ffb5226a514facea0a57f28e2d9a2ced8f30953";
        constexpr std::string_view kPluginName =
            "OgcLandTextureSelectionFixtureV7.esp";
        constexpr std::uint32_t kArtifactSize = 121344u;
        constexpr std::size_t kMaximumContentBytes = 512u;
        constexpr std::array<std::string_view, 3u> kContentPaths{
            R"(textures\ogc\land_v7_k0.dds)",
            R"(textures\ogc\land_v7_k1.dds)",
            R"(textures\ogc\land_v7_k2.dds)" };
        constexpr RE::FormID kWorldspaceLocalId = 0x000800u;
        constexpr std::size_t kCaseCount = 13u;
        constexpr std::size_t kPointCount = 25u;
        constexpr std::array<std::int8_t, 3u> kScalarFingerprints{
            17, 34, 51 };
        constexpr std::array<std::string_view, 3u> kScalarAdmissionFailures{
            "fixture-texture-k0-scalar-refused",
            "fixture-texture-k1-scalar-refused",
            "fixture-texture-k2-scalar-refused" };
        constexpr std::array<std::string_view, 3u> kTextureSetAdmissionFailures{
            "fixture-texture-k0-texture-set-refused",
            "fixture-texture-k1-texture-set-refused",
            "fixture-texture-k2-texture-set-refused" };
        constexpr std::array<std::string_view, 3u> kTextureContentAdmissionFailures{
            "fixture-texture-k0-content-refused",
            "fixture-texture-k1-content-refused",
            "fixture-texture-k2-content-refused" };
        constexpr std::array<RE::FormID, 3u> kTextureSetIds{
            0x000804u, 0x000805u, 0x000806u };
        // QueueTick bounds scheduled tasks, not elapsed frames.  CommonLib's
        // task interface does not establish a one-task-per-frame relation.
        constexpr std::size_t kTaskBudget = 600u;

        struct CaseDefinition
        {
            std::string_view id;
            RE::FormID cellLocalId;
            std::int32_t cellX;
            std::int32_t cellY;
            std::size_t pointStart;
            std::size_t pointCount;
            bool landPresent;
        };

        // These constants are generated from the held v5 fixture/manifest digest
        // above.  They are a compile-time admission contract, not a second
        // runtime-readable source and do not contain expected engine labels.
        constexpr std::array<CaseDefinition, kCaseCount> kCases{
            CaseDefinition{ "base-only-zero-alpha", 0x400001u, 0, 0, 0, 1, true },
            CaseDefinition{ "null-base-reference", 0x400002u, 4, 0, 1, 1, true },
            CaseDefinition{ "full-alpha", 0x400003u, 8, 0, 2, 1, true },
            CaseDefinition{ "single-vertex-alpha", 0x400004u, 12, 0, 3, 1, true },
            CaseDefinition{ "equal-layer-tie-forward", 0x400005u, 16, 0, 4, 1, true },
            CaseDefinition{ "equal-layer-tie-reversed-serialized-order", 0x400006u, 20, 0, 5, 1, true },
            CaseDefinition{ "quadrant-boundary-cross-five", 0x400007u, 0, 4, 6, 5, true },
            CaseDefinition{ "alpha-grid-boundary", 0x400008u, 4, 4, 11, 5, true },
            CaseDefinition{ "adjacent-cell-boundary", 0x400009u, 8, 4, 16, 5, true },
            CaseDefinition{ "duplicate-btxt-atxt", 0x40000Au, 12, 4, 21, 1, true },
            CaseDefinition{ "duplicate-vtxt", 0x40000Bu, 16, 4, 22, 1, true },
            CaseDefinition{ "missing-land", 0x40000Cu, 20, 4, 23, 1, false },
            CaseDefinition{ "null-alpha-reference", 0x40000Du, 0, 8, 24, 1, true },
        };

        struct PointDefinition
        {
            std::int32_t x;
            std::int32_t y;
            std::size_t caseIndex;
            std::size_t ordinal;
            std::size_t expectedCellIndex;
        };

        constexpr std::array<PointDefinition, kPointCount> kPoints{
            PointDefinition{ 512, 512, 0, 0, 0 },
            PointDefinition{ 16896, 512, 1, 0, 1 },
            PointDefinition{ 33024, 256, 2, 0, 2 },
            PointDefinition{ 49536, 384, 3, 0, 3 },
            PointDefinition{ 66048, 512, 4, 0, 4 },
            PointDefinition{ 82432, 512, 5, 0, 5 },
            PointDefinition{ 2048, 17408, 6, 0, 6 },
            PointDefinition{ 2049, 17408, 6, 1, 6 },
            PointDefinition{ 2047, 17408, 6, 2, 6 },
            PointDefinition{ 2048, 17409, 6, 3, 6 },
            PointDefinition{ 2048, 17407, 6, 4, 6 },
            PointDefinition{ 16512, 16512, 7, 0, 7 },
            PointDefinition{ 16513, 16512, 7, 1, 7 },
            PointDefinition{ 16511, 16512, 7, 2, 7 },
            PointDefinition{ 16512, 16513, 7, 3, 7 },
            PointDefinition{ 16512, 16511, 7, 4, 7 },
            PointDefinition{ 36864, 17408, 8, 0, 13 },
            PointDefinition{ 36865, 17408, 8, 1, 13 },
            PointDefinition{ 36863, 17408, 8, 2, 8 },
            PointDefinition{ 36864, 17409, 8, 3, 13 },
            PointDefinition{ 36864, 17407, 8, 4, 13 },
            PointDefinition{ 49920, 17152, 9, 0, 9 },
            PointDefinition{ 66432, 17280, 10, 0, 10 },
            PointDefinition{ 82944, 17408, 11, 0, 11 },
            PointDefinition{ 1152, 33920, 12, 0, 12 },
        };

        constexpr std::array<RE::FormID, kCaseCount + 1u> kCellLocalIds{
            0x400001u, 0x400002u, 0x400003u, 0x400004u, 0x400005u,
            0x400006u, 0x400007u, 0x400008u, 0x400009u, 0x40000Au,
            0x40000Bu, 0x40000Cu, 0x40000Du, 0x410001u };
        constexpr std::array<std::int32_t, kCaseCount + 1u> kCellXs{
            0, 4, 8, 12, 16, 20, 0, 4, 8, 12, 16, 20, 0, 9 };
        constexpr std::array<std::int32_t, kCaseCount + 1u> kCellYs{
            0, 0, 0, 0, 0, 0, 4, 4, 4, 4, 4, 4, 8, 4 };
        constexpr std::array<RE::FormID, kCaseCount + 1u> kLandLocalIds{
            0x500000u, 0x500001u, 0x500002u, 0x500003u, 0x500004u,
            0x500005u, 0x500006u, 0x500007u, 0x500008u, 0x500009u,
            0x50000Au, 0u, 0x50000Cu, 0x510020u };

        enum class Label : std::uint8_t
        {
            kK0,
            kK1,
            kK2,
            kNull,
        };

        enum class IdentityRelation : std::uint8_t
        {
            kDirectForm,
            kAnonymousFingerprint,
            kNoTexture,
        };

        struct Observation
        {
            std::size_t pointIndex{};
            Label label{ Label::kNull };
            IdentityRelation identity{ IdentityRelation::kNoTexture };
        };

        struct RuntimeFixture
        {
            const RE::TESFile* plugin{};
            RE::TESWorldSpace* worldspace{};
            std::array<RE::TESLandTexture*, 3u> textures{};
            std::array<RE::BGSTextureSet*, 3u> textureSets{};
            std::array<RE::TESObjectCELL*, kCaseCount + 1u> cells{};
            std::array<RE::TESObjectLAND*, kCaseCount + 1u> lands{};
        };

        enum class FixtureAdmissionFailure : std::uint8_t
        {
            kNone,
            kPluginHandler,
            kPluginLookup,
            kPluginIdentity,
            kPluginList,
            kPluginMultiplicity,
            kPluginIndex,
            kContract,
            kRecord,
            kCellCoordinates,
            kCellExterior,
            kLandParent,
            kTextureScalar,
            kTextureSet,
            kTextureContent,
            kInternal,
        };

        enum class FixtureRecord : std::uint8_t
        {
            kWorldspace,
            kTexture,
            kCell,
            kLand,
        };

        enum class RecordResolutionFailure : std::uint8_t
        {
            kNone,
            kLookup,
            kType,
            kLocalId,
            kOwner,
            kAdditionalSource,
        };

        struct FixtureAdmissionResult
        {
            FixtureAdmissionFailure failure{ FixtureAdmissionFailure::kNone };
            std::size_t index{};
            FixtureRecord record{ FixtureRecord::kWorldspace };
            RecordResolutionFailure resolution{
                RecordResolutionFailure::kLookup };
        };

        constexpr std::array<std::string_view, 5u> kWorldspaceFailures{
            "fixture-worldspace-lookup-refused",
            "fixture-worldspace-type-refused",
            "fixture-worldspace-local-id-refused",
            "fixture-worldspace-owner-refused",
            "fixture-worldspace-override-refused" };
        constexpr std::array<std::array<std::string_view, 5u>, 3u>
            kTextureFailures{{
                { "fixture-texture-k0-lookup-refused",
                  "fixture-texture-k0-type-refused",
                  "fixture-texture-k0-local-id-refused",
                  "fixture-texture-k0-owner-refused",
                  "fixture-texture-k0-override-refused" },
                { "fixture-texture-k1-lookup-refused",
                  "fixture-texture-k1-type-refused",
                  "fixture-texture-k1-local-id-refused",
                  "fixture-texture-k1-owner-refused",
                  "fixture-texture-k1-override-refused" },
                { "fixture-texture-k2-lookup-refused",
                  "fixture-texture-k2-type-refused",
                  "fixture-texture-k2-local-id-refused",
                  "fixture-texture-k2-owner-refused",
                  "fixture-texture-k2-override-refused" } }};
        constexpr std::array<std::array<std::string_view, 5u>, kCaseCount + 1u>
            kCellResolutionFailures{{
                { "fixture-cell-00-lookup-refused", "fixture-cell-00-type-refused",
                  "fixture-cell-00-local-id-refused", "fixture-cell-00-owner-refused",
                  "fixture-cell-00-override-refused" },
                { "fixture-cell-01-lookup-refused", "fixture-cell-01-type-refused",
                  "fixture-cell-01-local-id-refused", "fixture-cell-01-owner-refused",
                  "fixture-cell-01-override-refused" },
                { "fixture-cell-02-lookup-refused", "fixture-cell-02-type-refused",
                  "fixture-cell-02-local-id-refused", "fixture-cell-02-owner-refused",
                  "fixture-cell-02-override-refused" },
                { "fixture-cell-03-lookup-refused", "fixture-cell-03-type-refused",
                  "fixture-cell-03-local-id-refused", "fixture-cell-03-owner-refused",
                  "fixture-cell-03-override-refused" },
                { "fixture-cell-04-lookup-refused", "fixture-cell-04-type-refused",
                  "fixture-cell-04-local-id-refused", "fixture-cell-04-owner-refused",
                  "fixture-cell-04-override-refused" },
                { "fixture-cell-05-lookup-refused", "fixture-cell-05-type-refused",
                  "fixture-cell-05-local-id-refused", "fixture-cell-05-owner-refused",
                  "fixture-cell-05-override-refused" },
                { "fixture-cell-06-lookup-refused", "fixture-cell-06-type-refused",
                  "fixture-cell-06-local-id-refused", "fixture-cell-06-owner-refused",
                  "fixture-cell-06-override-refused" },
                { "fixture-cell-07-lookup-refused", "fixture-cell-07-type-refused",
                  "fixture-cell-07-local-id-refused", "fixture-cell-07-owner-refused",
                  "fixture-cell-07-override-refused" },
                { "fixture-cell-08-lookup-refused", "fixture-cell-08-type-refused",
                  "fixture-cell-08-local-id-refused", "fixture-cell-08-owner-refused",
                  "fixture-cell-08-override-refused" },
                { "fixture-cell-09-lookup-refused", "fixture-cell-09-type-refused",
                  "fixture-cell-09-local-id-refused", "fixture-cell-09-owner-refused",
                  "fixture-cell-09-override-refused" },
                { "fixture-cell-10-lookup-refused", "fixture-cell-10-type-refused",
                  "fixture-cell-10-local-id-refused", "fixture-cell-10-owner-refused",
                  "fixture-cell-10-override-refused" },
                { "fixture-cell-11-lookup-refused", "fixture-cell-11-type-refused",
                  "fixture-cell-11-local-id-refused", "fixture-cell-11-owner-refused",
                  "fixture-cell-11-override-refused" },
                { "fixture-cell-12-lookup-refused", "fixture-cell-12-type-refused",
                  "fixture-cell-12-local-id-refused", "fixture-cell-12-owner-refused",
                  "fixture-cell-12-override-refused" },
                { "fixture-cell-13-lookup-refused", "fixture-cell-13-type-refused",
                  "fixture-cell-13-local-id-refused", "fixture-cell-13-owner-refused",
                  "fixture-cell-13-override-refused" } }};
        // Index 11 is the intentional missing-LAND case and is represented by
        // empty entries so no impossible diagnostic can be produced for it.
        constexpr std::array<std::array<std::string_view, 5u>, kCaseCount + 1u>
            kLandResolutionFailures{{
                { "fixture-land-00-lookup-refused", "fixture-land-00-type-refused",
                  "fixture-land-00-local-id-refused", "fixture-land-00-owner-refused",
                  "fixture-land-00-override-refused" },
                { "fixture-land-01-lookup-refused", "fixture-land-01-type-refused",
                  "fixture-land-01-local-id-refused", "fixture-land-01-owner-refused",
                  "fixture-land-01-override-refused" },
                { "fixture-land-02-lookup-refused", "fixture-land-02-type-refused",
                  "fixture-land-02-local-id-refused", "fixture-land-02-owner-refused",
                  "fixture-land-02-override-refused" },
                { "fixture-land-03-lookup-refused", "fixture-land-03-type-refused",
                  "fixture-land-03-local-id-refused", "fixture-land-03-owner-refused",
                  "fixture-land-03-override-refused" },
                { "fixture-land-04-lookup-refused", "fixture-land-04-type-refused",
                  "fixture-land-04-local-id-refused", "fixture-land-04-owner-refused",
                  "fixture-land-04-override-refused" },
                { "fixture-land-05-lookup-refused", "fixture-land-05-type-refused",
                  "fixture-land-05-local-id-refused", "fixture-land-05-owner-refused",
                  "fixture-land-05-override-refused" },
                { "fixture-land-06-lookup-refused", "fixture-land-06-type-refused",
                  "fixture-land-06-local-id-refused", "fixture-land-06-owner-refused",
                  "fixture-land-06-override-refused" },
                { "fixture-land-07-lookup-refused", "fixture-land-07-type-refused",
                  "fixture-land-07-local-id-refused", "fixture-land-07-owner-refused",
                  "fixture-land-07-override-refused" },
                { "fixture-land-08-lookup-refused", "fixture-land-08-type-refused",
                  "fixture-land-08-local-id-refused", "fixture-land-08-owner-refused",
                  "fixture-land-08-override-refused" },
                { "fixture-land-09-lookup-refused", "fixture-land-09-type-refused",
                  "fixture-land-09-local-id-refused", "fixture-land-09-owner-refused",
                  "fixture-land-09-override-refused" },
                { "fixture-land-10-lookup-refused", "fixture-land-10-type-refused",
                  "fixture-land-10-local-id-refused", "fixture-land-10-owner-refused",
                  "fixture-land-10-override-refused" },
                { "", "", "", "", "" },
                { "fixture-land-12-lookup-refused", "fixture-land-12-type-refused",
                  "fixture-land-12-local-id-refused", "fixture-land-12-owner-refused",
                  "fixture-land-12-override-refused" },
                { "fixture-land-13-lookup-refused", "fixture-land-13-type-refused",
                  "fixture-land-13-local-id-refused", "fixture-land-13-owner-refused",
                  "fixture-land-13-override-refused" } }};
        constexpr std::array<std::string_view, kCaseCount + 1u>
            kCellCoordinateFailures{
                "fixture-cell-00-coordinates-refused", "fixture-cell-01-coordinates-refused",
                "fixture-cell-02-coordinates-refused", "fixture-cell-03-coordinates-refused",
                "fixture-cell-04-coordinates-refused", "fixture-cell-05-coordinates-refused",
                "fixture-cell-06-coordinates-refused", "fixture-cell-07-coordinates-refused",
                "fixture-cell-08-coordinates-refused", "fixture-cell-09-coordinates-refused",
                "fixture-cell-10-coordinates-refused", "fixture-cell-11-coordinates-refused",
                "fixture-cell-12-coordinates-refused", "fixture-cell-13-coordinates-refused" };
        constexpr std::array<std::string_view, kCaseCount + 1u>
            kCellExteriorFailures{
                "fixture-cell-00-exterior-refused", "fixture-cell-01-exterior-refused",
                "fixture-cell-02-exterior-refused", "fixture-cell-03-exterior-refused",
                "fixture-cell-04-exterior-refused", "fixture-cell-05-exterior-refused",
                "fixture-cell-06-exterior-refused", "fixture-cell-07-exterior-refused",
                "fixture-cell-08-exterior-refused", "fixture-cell-09-exterior-refused",
                "fixture-cell-10-exterior-refused", "fixture-cell-11-exterior-refused",
                "fixture-cell-12-exterior-refused", "fixture-cell-13-exterior-refused" };
        constexpr std::array<std::string_view, kCaseCount + 1u>
            kLandParentFailures{
                "fixture-land-00-parent-refused", "fixture-land-01-parent-refused",
                "fixture-land-02-parent-refused", "fixture-land-03-parent-refused",
                "fixture-land-04-parent-refused", "fixture-land-05-parent-refused",
                "fixture-land-06-parent-refused", "fixture-land-07-parent-refused",
                "fixture-land-08-parent-refused", "fixture-land-09-parent-refused",
                "fixture-land-10-parent-refused", "",
                "fixture-land-12-parent-refused", "fixture-land-13-parent-refused" };

        constexpr std::size_t ResolutionFailureIndex(
            RecordResolutionFailure failure) noexcept
        {
            const auto raw = static_cast<std::size_t>(failure);
            return raw == 0u ? 5u : raw - 1u;
        }

        std::string_view RecordFailureName(
            FixtureRecord record,
            RecordResolutionFailure failure,
            std::size_t index) noexcept
        {
            const auto failureIndex = ResolutionFailureIndex(failure);
            if (failureIndex >= 5u) {
                return "fixture-admission-internal-refused";
            }
            switch (record) {
            case FixtureRecord::kWorldspace:
                return index == 0u ? kWorldspaceFailures[failureIndex] :
                    "fixture-admission-internal-refused";
            case FixtureRecord::kTexture:
                return index < kTextureFailures.size() ?
                    kTextureFailures[index][failureIndex] :
                    "fixture-admission-internal-refused";
            case FixtureRecord::kCell:
                return index < kCellResolutionFailures.size() ?
                    kCellResolutionFailures[index][failureIndex] :
                    "fixture-admission-internal-refused";
            case FixtureRecord::kLand:
                if (index >= kLandResolutionFailures.size() || index == 11u ||
                    kLandResolutionFailures[index][failureIndex].empty()) {
                    return "fixture-admission-internal-refused";
                }
                return kLandResolutionFailures[index][failureIndex];
            }
            return "fixture-admission-internal-refused";
        }

        constexpr FixtureAdmissionResult AdmissionFailure(
            FixtureAdmissionFailure failure,
            std::size_t index = 0u) noexcept
        {
            return FixtureAdmissionResult{ failure, index };
        }

        constexpr FixtureAdmissionResult AdmissionRecordFailure(
            FixtureRecord record,
            RecordResolutionFailure failure,
            std::size_t index = 0u) noexcept
        {
            return FixtureAdmissionResult{
                FixtureAdmissionFailure::kRecord, index, record, failure };
        }

        constexpr std::string_view ScalarAdmissionFailureName(
            std::size_t index) noexcept
        {
            return index < kScalarAdmissionFailures.size() ?
                kScalarAdmissionFailures[index] :
                "fixture-admission-internal-refused";
        }

        std::string_view AdmissionFailureName(
            FixtureAdmissionResult result) noexcept
        {
            switch (result.failure) {
            case FixtureAdmissionFailure::kNone: return {};
            case FixtureAdmissionFailure::kPluginHandler:
                return "fixture-plugin-handler-refused";
            case FixtureAdmissionFailure::kPluginLookup:
                return "fixture-plugin-lookup-refused";
            case FixtureAdmissionFailure::kPluginIdentity:
                return "fixture-plugin-identity-refused";
            case FixtureAdmissionFailure::kPluginList:
                return "fixture-plugin-list-refused";
            case FixtureAdmissionFailure::kPluginMultiplicity:
                return "fixture-plugin-multiplicity-refused";
            case FixtureAdmissionFailure::kPluginIndex:
                return "fixture-plugin-index-refused";
            case FixtureAdmissionFailure::kContract:
                return "fixture-contract-refused";
            case FixtureAdmissionFailure::kRecord:
                return RecordFailureName(
                    result.record, result.resolution, result.index);
            case FixtureAdmissionFailure::kCellCoordinates:
                return result.index < kCellCoordinateFailures.size() ?
                    kCellCoordinateFailures[result.index] :
                    "fixture-admission-internal-refused";
            case FixtureAdmissionFailure::kCellExterior:
                return result.index < kCellExteriorFailures.size() ?
                    kCellExteriorFailures[result.index] :
                    "fixture-admission-internal-refused";
            case FixtureAdmissionFailure::kLandParent:
                return result.index < kLandParentFailures.size() &&
                    !kLandParentFailures[result.index].empty() ?
                    kLandParentFailures[result.index] :
                    "fixture-admission-internal-refused";
            case FixtureAdmissionFailure::kTextureScalar:
                return ScalarAdmissionFailureName(result.index);
            case FixtureAdmissionFailure::kTextureSet:
                return result.index < kTextureSetAdmissionFailures.size() ?
                    kTextureSetAdmissionFailures[result.index] :
                    "fixture-admission-internal-refused";
            case FixtureAdmissionFailure::kTextureContent:
                return result.index < kTextureContentAdmissionFailures.size() ?
                    kTextureContentAdmissionFailures[result.index] :
                    "fixture-admission-internal-refused";
            case FixtureAdmissionFailure::kInternal:
                return "fixture-admission-internal-refused";
            }
            return "fixture-admission-internal-refused";
        }

        RuntimeFixture g_fixture;
        std::array<Observation, kPointCount> g_observations{};
        std::string g_runId;
        std::uint32_t g_repetition{};
        std::size_t g_caseIndex{};
        std::size_t g_pointOrdinal{};
        std::size_t g_taskCount{};
        bool g_moveRequested{};
        bool g_terminal{};
        std::atomic<bool> g_lifecycleRegistered{ false };
        std::atomic<bool> g_mainMenuReady{ false };
        std::atomic<bool> g_taskScheduled{ false };

        std::optional<std::string> Environment(const char* name)
        {
            std::array<char, 512u> value{};
            const auto length = GetEnvironmentVariableA(
                name,
                value.data(),
                static_cast<DWORD>(value.size()));
            if (length == 0u || length >= value.size()) {
                return std::nullopt;
            }
            return std::string(value.data(), length);
        }

        bool IsLowerHexSha256(std::string_view value) noexcept
        {
            if (value.size() != 64u) {
                return false;
            }
            return std::all_of(value.begin(), value.end(), [](char character) {
                return (character >= '0' && character <= '9') ||
                    (character >= 'a' && character <= 'f');
            });
        }

        bool ExactEnvironment(
            const char* name,
            std::string_view expected)
        {
            const auto value = Environment(name);
            return value && *value == expected;
        }

        bool ParseRepetition(std::string_view value, std::uint32_t& output)
        {
            if (value.size() != 6u || value[0] != 'r' || value[1] != 'u' ||
                value[2] != 'n' || value[3] != '-') {
                return false;
            }
            const auto first = value[4];
            const auto second = value[5];
            if (first < '0' || first > '9' || second < '0' || second > '9') {
                return false;
            }
            output = static_cast<std::uint32_t>((first - '0') * 10u +
                                                (second - '0'));
            return output >= 1u && output <= 3u;
        }

        void AppendJsonString(std::string& output, std::string_view value)
        {
            output.push_back('"');
            for (const auto character : value) {
                if (character == '\\' || character == '"') {
                    output.push_back('\\');
                }
                output.push_back(character);
            }
            output.push_back('"');
        }

        void AppendCommonIdentity(std::string& output, std::string_view event)
        {
            output.append("{\"schema\":7,\"event\":");
            AppendJsonString(output, event);
            output.append(",\"contract\":");
            AppendJsonString(output, kContract);
            output.append(",\"runtime_target\":");
            AppendJsonString(output, kRuntimeTarget);
            output.append(",\"fixture_sha256\":");
            AppendJsonString(output, kManifestSha256);
            output.append(",\"artifact_id\":");
            AppendJsonString(output, kArtifactId);
            output.append(",\"artifact_sha256\":");
            AppendJsonString(output, kArtifactSha256);
            output.append(",\"native_execution\":true");
        }

        std::string LabelJson(Label label)
        {
            switch (label) {
            case Label::kK0: return "\"K0\"";
            case Label::kK1: return "\"K1\"";
            case Label::kK2: return "\"K2\"";
            case Label::kNull: return "null";
            }
            return "null";
        }

        std::string_view IdentityName(IdentityRelation identity) noexcept
        {
            switch (identity) {
            case IdentityRelation::kDirectForm: return "direct-form";
            case IdentityRelation::kAnonymousFingerprint: return "anonymous-nested-content";
            case IdentityRelation::kNoTexture: return "no-texture";
            }
            return "no-texture";
        }

        struct NestedDiagnostic
        {
            std::size_t caseIndex{};
            std::size_t pointIndex{};
            NestedProvenanceResult provenance{};
            NestedContentResult content{};
        };

        std::string BuildTerminal(
            std::string_view status,
            std::size_t observationCount,
            std::string_view failure,
            const NestedDiagnostic* diagnostic = nullptr)
        {
            std::string output;
            output.reserve(512u);
            AppendCommonIdentity(output, kTerminalEvent);
            output.append(",\"run_id\":");
            AppendJsonString(output, g_runId);
            output.append(",\"role\":");
            AppendJsonString(output, g_runId);
            output.append(",\"repetition\":");
            output.append(std::to_string(g_repetition));
            output.append(",\"status\":");
            AppendJsonString(output, status);
            output.append(",\"observation_count\":");
            output.append(std::to_string(observationCount));
            if (diagnostic) {
                output.append(",\"case_index\":");
                output.append(std::to_string(diagnostic->caseIndex));
                output.append(",\"point_index\":");
                output.append(std::to_string(diagnostic->pointIndex));
                output.append(",\"nested_pointer_relation\":");
                AppendJsonString(
                    output,
                    NestedPointerRelationName(diagnostic->provenance.pointer));
                output.append(",\"nested_id_relation\":");
                AppendJsonString(
                    output,
                    NestedIdRelationName(diagnostic->provenance.id));
                output.append(",\"nested_source_relation\":");
                AppendJsonString(
                    output,
                    NestedSourceRelationName(diagnostic->provenance.source));
                output.append(",\"content_relation\":");
                AppendJsonString(
                    output,
                    NestedContentRelationName(diagnostic->content.relation));
            }
            if (!failure.empty()) {
                output.append(",\"failure\":");
                AppendJsonString(output, failure);
            }
            output.push_back('}');
            return output;
        }

        std::string BuildObservation(const Observation& observation)
        {
            const auto& point = kPoints[observation.pointIndex];
            const auto& definition = kCases[point.caseIndex];
            constexpr std::array<std::string_view, 5u> kPointOrder{
                "center", "+x", "-x", "+y", "-y" };
            std::string output;
            output.reserve(640u);
            AppendCommonIdentity(output, kObservationEvent);
            output.append(",\"run_id\":");
            AppendJsonString(output, g_runId);
            output.append(",\"repetition\":");
            output.append(std::to_string(g_repetition));
            output.append(",\"case_id\":");
            AppendJsonString(output, definition.id);
            output.append(",\"point_ordinal\":");
            output.append(std::to_string(point.ordinal));
            output.append(",\"point_order\":");
            AppendJsonString(output, kPointOrder[point.ordinal]);
            output.append(",\"query_position\":{\"x\":");
            AppendJsonString(output, std::to_string(point.x));
            output.append(",\"y\":");
            AppendJsonString(output, std::to_string(point.y));
            output.append(",\"z\":\"0\"},\"returned_label\":");
            output.append(LabelJson(observation.label));
            output.append(",\"identity_relation\":");
            AppendJsonString(output, IdentityName(observation.identity));
            output.push_back('}');
            return output;
        }

        void EmitTerminal(
            std::string_view status,
            std::size_t observationCount,
            std::string_view failure,
            const NestedDiagnostic* diagnostic = nullptr)
        {
            try {
                SKSE::log::info(
                    "{}",
                    BuildTerminal(status, observationCount, failure, diagnostic));
            } catch (...) {
                // A logger failure cannot safely be turned into a second
                // unbounded diagnostic.  The state remains terminal.
            }
        }

        void Refuse(
            std::string_view failure,
            const NestedDiagnostic* diagnostic = nullptr)
        {
            if (g_terminal) {
                return;
            }
            g_terminal = true;
            EmitTerminal("refused", 0u, failure, diagnostic);
        }

        template <class T>
        struct RecordResolutionResult
        {
            T* value{};
            RecordResolutionFailure failure{
                RecordResolutionFailure::kLookup };
        };

        bool TextureSetContentMatchesAdmission(
            const RE::BGSTextureSet* textureSet,
            std::size_t index) noexcept;

        template <class T>
        RecordResolutionResult<T> ResolveOwned(
            RE::TESDataHandler* dataHandler,
            const RE::TESFile* plugin,
            RE::FormID localFormId)
        {
            if (!dataHandler || !plugin) {
                return { nullptr, RecordResolutionFailure::kLookup };
            }
            // Use the untyped lookup first.  CommonLib's typed overload folds
            // both a missing record and a wrong runtime type into nullptr,
            // which would hide the next diagnostic branch.
            auto* form = dataHandler->LookupForm(localFormId, kPluginName);
            if (!form) {
                return { nullptr, RecordResolutionFailure::kLookup };
            }
            if (!form->Is(T::FORMTYPE)) {
                return { nullptr, RecordResolutionFailure::kType };
            }
            // GetFile(index) returns array->back() for out-of-range indexes,
            // so it cannot be used as an absence sentinel for overrides.
            // Inspect the public TESFileArray instead.  A multi-source form
            // is deterministically classified as an override before its
            // first-source identity is considered; a one-source form must
            // name this exact plugin before GetLocalFormID() is called.
            auto* sources = form->sourceFiles.array;
            if (!sources || sources->empty()) {
                return { nullptr, RecordResolutionFailure::kOwner };
            }
            if (sources->size() > 1u) {
                return { nullptr, RecordResolutionFailure::kAdditionalSource };
            }
            auto* firstSource = (*sources)[0];
            if (!firstSource || firstSource != plugin) {
                return { nullptr, RecordResolutionFailure::kOwner };
            }
            if (form->GetLocalFormID() != localFormId) {
                return { nullptr, RecordResolutionFailure::kLocalId };
            }
            return { static_cast<T*>(form), RecordResolutionFailure::kNone };
        }

        FixtureAdmissionResult LoadedPluginIsUnique(
            RE::TESDataHandler* dataHandler,
            const RE::TESFile*& output)
        {
            if (!dataHandler) {
                return AdmissionFailure(FixtureAdmissionFailure::kPluginHandler);
            }
            output = dataHandler->LookupLoadedModByName(kPluginName);
            if (!output) {
                return AdmissionFailure(FixtureAdmissionFailure::kPluginLookup);
            }
            if (output->IsLight() || output->GetFilename() != kPluginName) {
                return AdmissionFailure(FixtureAdmissionFailure::kPluginIdentity);
            }
            std::size_t matches = 0u;
            const auto count = dataHandler->GetLoadedModCount();
            auto** mods = dataHandler->GetLoadedMods();
            if (!mods) {
                return AdmissionFailure(FixtureAdmissionFailure::kPluginList);
            }
            for (std::uint8_t index = 0u; index < count; ++index) {
                if (mods[index] && mods[index]->GetFilename() == kPluginName) {
                    ++matches;
                }
            }
            if (matches != 1u) {
                return AdmissionFailure(FixtureAdmissionFailure::kPluginMultiplicity);
            }
            const auto compileIndex = output->GetCompileIndex();
            if (compileIndex >= count || mods[compileIndex] != output) {
                return AdmissionFailure(FixtureAdmissionFailure::kPluginIndex);
            }
            return AdmissionFailure(FixtureAdmissionFailure::kNone);
        }

        FixtureAdmissionResult AdmitFixture()
        {
            // The runtime can inspect loaded records and source ownership, but
            // it cannot cryptographically read the staged ESP bytes here. The
            // manifest/artifact values are caller-bound identity assertions;
            // the offline stage runner binds generated bytes to the digest.
            auto* dataHandler = RE::TESDataHandler::GetSingleton();
            const auto pluginFailure =
                LoadedPluginIsUnique(dataHandler, g_fixture.plugin);
            if (pluginFailure.failure != FixtureAdmissionFailure::kNone) {
                return pluginFailure;
            }
            if (!IsLowerHexSha256(kManifestSha256) ||
                !IsLowerHexSha256(kArtifactSha256) || kArtifactSize == 0u) {
                return AdmissionFailure(FixtureAdmissionFailure::kContract);
            }
            const auto worldspace = ResolveOwned<RE::TESWorldSpace>(
                dataHandler, g_fixture.plugin, kWorldspaceLocalId);
            if (!worldspace.value) {
                return AdmissionRecordFailure(
                    FixtureRecord::kWorldspace, worldspace.failure);
            }
            g_fixture.worldspace = worldspace.value;
            for (std::size_t index = 0u; index < kTextureSetIds.size(); ++index) {
                const auto textureSet = ResolveOwned<RE::BGSTextureSet>(
                    dataHandler, g_fixture.plugin, kTextureSetIds[index]);
                if (!textureSet.value) {
                    return AdmissionRecordFailure(
                        FixtureRecord::kTexture, textureSet.failure, index);
                }
                g_fixture.textureSets[index] = textureSet.value;
            }
            constexpr std::array<RE::FormID, 3u> kTextureIds{
                0x000801u, 0x000802u, 0x000803u };
            for (std::size_t index = 0u; index < kTextureIds.size(); ++index) {
                const auto texture = ResolveOwned<RE::TESLandTexture>(
                    dataHandler, g_fixture.plugin, kTextureIds[index]);
                if (!texture.value) {
                    return AdmissionRecordFailure(
                        FixtureRecord::kTexture, texture.failure, index);
                }
                if (texture.value->specularExponent != kScalarFingerprints[index]) {
                    return AdmissionFailure(FixtureAdmissionFailure::kTextureScalar, index);
                }
                if (texture.value->textureSet != g_fixture.textureSets[index]) {
                    return AdmissionFailure(FixtureAdmissionFailure::kTextureSet, index);
                }
                if (!TextureSetContentMatchesAdmission(
                        g_fixture.textureSets[index], index)) {
                    return AdmissionFailure(FixtureAdmissionFailure::kTextureContent, index);
                }
                g_fixture.textures[index] = texture.value;
            }
            for (std::size_t index = 0u; index < g_fixture.cells.size(); ++index) {
                const auto cell = ResolveOwned<RE::TESObjectCELL>(
                    dataHandler, g_fixture.plugin, kCellLocalIds[index]);
                if (!cell.value) {
                    return AdmissionRecordFailure(
                        FixtureRecord::kCell, cell.failure, index);
                }
                g_fixture.cells[index] = cell.value;
                const auto* coordinates = g_fixture.cells[index]->GetCoordinates();
                if (!coordinates || coordinates->cellX != kCellXs[index] ||
                    coordinates->cellY != kCellYs[index]) {
                    return AdmissionFailure(
                        FixtureAdmissionFailure::kCellCoordinates, index);
                }
                if (!g_fixture.cells[index]->IsExteriorCell()) {
                    return AdmissionFailure(
                        FixtureAdmissionFailure::kCellExterior, index);
                }
                const bool expectedLand = index == kCaseCount ||
                    kCases[index].landPresent;
                if (expectedLand) {
                    const auto land = ResolveOwned<RE::TESObjectLAND>(
                        dataHandler, g_fixture.plugin, kLandLocalIds[index]);
                    if (!land.value) {
                        return AdmissionRecordFailure(
                            FixtureRecord::kLand, land.failure, index);
                    }
                    g_fixture.lands[index] = land.value;
                    if (g_fixture.lands[index]->GetSaveParentCell() !=
                        g_fixture.cells[index]) {
                        return AdmissionFailure(
                            FixtureAdmissionFailure::kLandParent, index);
                    }
                }
            }
            return AdmissionFailure(FixtureAdmissionFailure::kNone);
        }

        bool CoordinatesMatch(
            RE::TESObjectCELL* cell,
            std::size_t cellIndex)
        {
            if (!cell || cellIndex >= kCellXs.size()) {
                return false;
            }
            const auto* coordinates = cell->GetCoordinates();
            return coordinates && coordinates->cellX == kCellXs[cellIndex] &&
                coordinates->cellY == kCellYs[cellIndex];
        }

        bool WorldspaceMatch(RE::TESObjectCELL* cell)
        {
            if (!cell || !g_fixture.worldspace) {
                return false;
            }
            const auto& runtime = cell->GetRuntimeData();
            return runtime.worldSpace == g_fixture.worldspace;
        }

        bool LandReady(
            RE::TESObjectCELL* cell,
            std::size_t cellIndex)
        {
            if (!cell || cellIndex >= g_fixture.cells.size()) {
                return false;
            }
            auto* land = cell->GetRuntimeData().cellLand;
            const bool expectedPresent = cellIndex != 11u;
            if (!expectedPresent) {
                return land == nullptr;
            }
            return land == g_fixture.lands[cellIndex] && land != nullptr &&
                land->GetSaveParentCell() == cell && land->loadedData != nullptr;
        }

        bool CurrentCaseReady()
        {
            if (g_caseIndex >= kCases.size()) {
                return false;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return false;
            }
            auto* parent = player->GetParentCell();
            // The adjacent-boundary case intentionally starts in its case
            // CELL while its boundary point resolves to the explicit
            // neighboring CELL. PointReady performs the per-position owner
            // check; this gate must not force every point onto one owner.
            return parent == g_fixture.cells[g_caseIndex] &&
                parent->IsAttached() && CoordinatesMatch(parent, g_caseIndex) &&
                WorldspaceMatch(parent) && LandReady(parent, g_caseIndex);
        }

        bool PointReady(const PointDefinition& point)
        {
            auto* tes = RE::TES::GetSingleton();
            if (!tes || point.expectedCellIndex >= g_fixture.cells.size()) {
                return false;
            }
            auto* expected = g_fixture.cells[point.expectedCellIndex];
            auto* resolved = tes->GetCell(RE::NiPoint3{
                static_cast<float>(point.x),
                static_cast<float>(point.y),
                0.0F });
            return resolved == expected && resolved->IsAttached() &&
                CoordinatesMatch(resolved, point.expectedCellIndex) &&
                WorldspaceMatch(resolved) &&
                LandReady(resolved, point.expectedCellIndex);
        }

        struct TextureClassification
        {
            Label label{ Label::kNull };
            IdentityRelation identity{ IdentityRelation::kNoTexture };
            std::string_view failure{};
            std::optional<NestedProvenanceResult> nested{};
            std::optional<NestedContentResult> content{};
        };

        NestedSourceRelation NestedSource(
            const RE::BGSTextureSet* textureSet,
            const RE::TESFile* fixturePlugin) noexcept
        {
            if (!textureSet || !fixturePlugin) {
                return NestedSourceRelation::kNoOrEmptySource;
            }
            const auto* sources = textureSet->sourceFiles.array;
            if (!sources || sources->empty()) {
                return NestedSourceRelation::kNoOrEmptySource;
            }
            const auto sourceCount = sources->size();
            const auto* firstSource = sourceCount == 1u ? (*sources)[0] : nullptr;
            return ClassifyNestedSourceRelation(
                true, sourceCount, firstSource == fixturePlugin,
                firstSource != nullptr);
        }

        NestedPointerRelation NestedPointer(
            const RE::BGSTextureSet* textureSet) noexcept
        {
            for (std::size_t index = 0u; index < g_fixture.textureSets.size(); ++index) {
                if (textureSet == g_fixture.textureSets[index]) {
                    return static_cast<NestedPointerRelation>(index);
                }
            }
            return NestedPointerRelation::kOther;
        }

        std::array<std::uint32_t, 3u> NestedFixtureFormIds() noexcept
        {
            return {
                g_fixture.textureSets[0] ? g_fixture.textureSets[0]->GetFormID() : 0u,
                g_fixture.textureSets[1] ? g_fixture.textureSets[1]->GetFormID() : 0u,
                g_fixture.textureSets[2] ? g_fixture.textureSets[2]->GetFormID() : 0u,
            };
        }

        struct ContentPathResult
        {
            std::string_view value{};
            bool valid{ false };
        };

        ContentPathResult ContentPath(
            const RE::BGSTextureSet* textureSet,
            std::size_t slot) noexcept
        {
            if (!textureSet || slot >= RE::BSTextureSet::Textures::kUsedTotal) {
                return {};
            }
            const auto& texture = textureSet->textures[slot].textureName;
            const auto* data = texture.data();
            if (!data) {
                // A null BSFixedString is the same admitted empty category as
                // a non-null string whose first byte is NUL.
                return { {}, true };
            }
            const auto bounded = BoundedRuntimeContent(data, kMaximumContentBytes);
            if (!bounded) {
                // A non-null unterminated or overlong value is malformed, not
                // an empty slot.  Keep this distinction before normalization.
                return {};
            }
            return { *bounded, true };
        }

        bool TextureSetContentMatchesAdmission(
            const RE::BGSTextureSet* textureSet,
            std::size_t index) noexcept
        {
            if (!textureSet || index >= kContentPaths.size()) {
                return false;
            }
            const auto diffuse = ContentPath(textureSet, 0u);
            if (!diffuse.valid || diffuse.value != kContentPaths[index]) {
                return false;
            }
            for (std::size_t slot = 1u;
                 slot < RE::BSTextureSet::Textures::kUsedTotal; ++slot) {
                const auto value = ContentPath(textureSet, slot);
                // BSFixedString may represent an empty slot as either a null
                // data pointer or a first-NUL string.  Both are the admitted
                // empty category.  A non-null unterminated/oversized value is
                // malformed and must not be treated as empty.
                if (!value.valid || !value.value.empty()) {
                    return false;
                }
            }
            return true;
        }

        NestedContentResult ClassifyTextureSetContent(
            const RE::BGSTextureSet* textureSet) noexcept
        {
            if (!textureSet) {
                return { NestedContentRelation::kInvalid,
                    kNestedContentInvalidFailure };
            }
            const auto diffuse = ContentPath(textureSet, 0u);
            if (!diffuse.valid) {
                return { NestedContentRelation::kInvalid,
                    kNestedContentInvalidFailure };
            }
            return ClassifyNestedLandTextureContent(diffuse.value, kContentPaths);
        }

        TextureClassification ClassifyTexture(RE::TESLandTexture* texture) noexcept
        {
            if (!texture) {
                return {};
            }
            for (std::size_t index = 0u; index < g_fixture.textures.size(); ++index) {
                // The admitted form pointer and its local FormID together are
                // the only direct-form identity.  Scalar equality alone never
                // upgrades an anonymous result to direct-form.
                if (texture == g_fixture.textures[index] &&
                    texture->textureSet == g_fixture.textureSets[index] &&
                    texture->GetLocalFormID() == 0x000801u + index) {
                    return TextureClassification{
                        static_cast<Label>(index),
                        IdentityRelation::kDirectForm,
                        {},
                    };
                }
            }
            if (texture->GetFormID() != 0u) {
                return { Label::kNull, IdentityRelation::kNoTexture,
                    "unexpected-texture-provenance-nonzero-id-refused" };
            }
            if (texture->sourceFiles.array && !texture->sourceFiles.array->empty()) {
                return { Label::kNull, IdentityRelation::kNoTexture,
                    "unexpected-texture-provenance-anonymous-source-refused" };
            }
            if (!texture->textureSet) {
                return { Label::kNull, IdentityRelation::kNoTexture,
                    "unexpected-texture-provenance-anonymous-texture-set-null-refused" };
            }
            std::size_t matches = 0u;
            for (std::size_t index = 0u; index < g_fixture.textureSets.size(); ++index) {
                if (texture->textureSet == g_fixture.textureSets[index]) {
                    ++matches;
                }
            }
            if (matches == 0u) {
                const auto nested = ClassifyNestedLandTextureProvenance(
                    NestedPointer(texture->textureSet),
                    texture->textureSet->GetFormID(),
                    NestedFixtureFormIds(),
                    NestedSource(texture->textureSet, g_fixture.plugin));
                if (!nested.failure.empty()) {
                    TextureClassification result{
                        Label::kNull, IdentityRelation::kNoTexture,
                        nested.failure, nested, std::nullopt };
                    return result;
                }
                if (nested.id != NestedIdRelation::kZeroFormId ||
                    nested.source != NestedSourceRelation::kNoOrEmptySource) {
                    return { Label::kNull, IdentityRelation::kNoTexture,
                        "unexpected-texture-provenance-nested-invariant-refused" };
                }
                const auto content = ClassifyTextureSetContent(texture->textureSet);
                if (content.relation == NestedContentRelation::kK0 ||
                    content.relation == NestedContentRelation::kK1 ||
                    content.relation == NestedContentRelation::kK2) {
                    return { static_cast<Label>(static_cast<std::size_t>(content.relation)),
                        IdentityRelation::kAnonymousFingerprint, {}, nested, content };
                }
                return { Label::kNull, IdentityRelation::kNoTexture,
                    content.failure.empty() ? kNestedContentInvalidFailure : content.failure,
                    nested, content };
            }
            if (matches != 1u) {
                return { Label::kNull, IdentityRelation::kNoTexture,
                    "unexpected-texture-provenance-anonymous-ambiguous-refused" };
            }
            // A returned anonymous land texture that retains one controlled
            // TXST pointer is not a content observation.  Content is admitted
            // only through the v6 pointer-other / zero-ID / no-source gate
            // below, where the bounded TX00 classifier is called.
            return { Label::kNull, IdentityRelation::kNoTexture,
                "unexpected-texture-provenance-anonymous-nested-texture-set-refused" };
        }

        void PublishComplete()
        {
            try {
                std::string output;
                output.reserve(kPointCount * 512u + 512u);
                for (std::size_t index = 0u; index < g_observations.size(); ++index) {
                    if (index != 0u) {
                        output.push_back('\n');
                    }
                    output.append(BuildObservation(g_observations[index]));
                }
                output.push_back('\n');
                output.append(BuildTerminal("complete", kPointCount, {}));
                SKSE::log::info("{}", output);
                g_terminal = true;
            } catch (const std::bad_alloc&) {
                Refuse("allocation-failure");
            } catch (...) {
                Refuse("publication-failure");
            }
        }

        void QueueTick();

        void Tick()
        {
            if (g_terminal) {
                return;
            }
            if (++g_taskCount > kTaskBudget) {
                Refuse("task-budget-timeout");
                return;
            }
            try {
                // kDataLoaded queues this bounded await even when no menu-open
                // callback arrives. IsMenuOpen() also covers the event having
                // already occurred before our sink was installed.
                if (!g_mainMenuReady.load(std::memory_order_acquire)) {
                    auto* ui = RE::UI::GetSingleton();
                    if (ui && ui->IsMenuOpen(RE::MainMenu::MENU_NAME)) {
                        g_mainMenuReady.store(true, std::memory_order_release);
                    }
                }
                if (!g_mainMenuReady.load(std::memory_order_acquire)) {
                    QueueTick();
                    return;
                }
                if (!g_fixture.plugin) {
                    const auto admission = AdmitFixture();
                    if (admission.failure != FixtureAdmissionFailure::kNone) {
                        Refuse(AdmissionFailureName(admission));
                        return;
                    }
                }
                if (g_caseIndex >= kCaseCount) {
                    PublishComplete();
                    return;
                }
                if (!g_moveRequested) {
                    auto* player = RE::PlayerCharacter::GetSingleton();
                    if (!player || !g_fixture.cells[g_caseIndex] ||
                        !player->CenterOnCell(g_fixture.cells[g_caseIndex])) {
                        Refuse("center-on-cell-refused");
                        return;
                    }
                    g_moveRequested = true;
                    QueueTick();
                    return;
                }
                if (g_pointOrdinal == 0u && !CurrentCaseReady()) {
                    QueueTick();
                    return;
                }
                const auto& definition = kCases[g_caseIndex];
                const auto pointIndex = definition.pointStart + g_pointOrdinal;
                const auto& point = kPoints[pointIndex];
                if (!PointReady(point)) {
                    QueueTick();
                    return;
                }
                auto* tes = RE::TES::GetSingleton();
                if (!tes) {
                    Refuse("tes-singleton-unavailable");
                    return;
                }
                const auto texture = tes->GetLandTexture(RE::NiPoint3{
                    static_cast<float>(point.x),
                    static_cast<float>(point.y),
                    0.0F });
                const auto classification = ClassifyTexture(texture);
                if (!classification.failure.empty()) {
                    if (classification.nested) {
                        const NestedDiagnostic diagnostic{
                            g_caseIndex, pointIndex, *classification.nested,
                            classification.content.value_or(NestedContentResult{}) };
                        Refuse(classification.failure, &diagnostic);
                    } else {
                        Refuse(classification.failure);
                    }
                    return;
                }
                if (pointIndex >= kPoints.size() ||
                    kPoints[pointIndex].caseIndex != g_caseIndex ||
                    kPoints[pointIndex].ordinal != g_pointOrdinal) {
                    Refuse("unexpected-texture-provenance-contract-refused");
                    return;
                }
                g_observations[pointIndex] = Observation{
                    pointIndex, classification.label, classification.identity };
                ++g_pointOrdinal;
                if (g_pointOrdinal >= definition.pointCount) {
                    ++g_caseIndex;
                    g_pointOrdinal = 0u;
                    g_moveRequested = false;
                }
                QueueTick();
            } catch (const std::bad_alloc&) {
                Refuse("allocation-failure");
            } catch (...) {
                Refuse("probe-exception");
            }
        }

        void QueueTick()
        {
            if (g_terminal) {
                return;
            }
            bool expected = false;
            if (!g_taskScheduled.compare_exchange_strong(
                    expected,
                    true,
                    std::memory_order_acq_rel)) {
                return;
            }
            auto* tasks = SKSE::GetTaskInterface();
            if (!tasks) {
                g_taskScheduled.store(false, std::memory_order_release);
                Refuse("task-interface-unavailable");
                return;
            }
            tasks->AddTask([] {
                g_taskScheduled.store(false, std::memory_order_release);
                Tick();
            });
        }

        class MenuSink final :
            public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(
                const RE::MenuOpenCloseEvent* event,
                RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (event && event->opening &&
                    event->menuName == RE::MainMenu::MENU_NAME) {
                    g_mainMenuReady.store(true, std::memory_order_release);
                    QueueTick();
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            static MenuSink* GetSingleton()
            {
                static MenuSink sink;
                return std::addressof(sink);
            }
        };

        void MessageHandler(SKSE::MessagingInterface::Message* message)
        {
            if (!message || message->type != SKSE::MessagingInterface::kDataLoaded ||
                g_terminal) {
                return;
            }
            bool expected = false;
            if (!g_lifecycleRegistered.compare_exchange_strong(
                    expected,
                    true,
                    std::memory_order_acq_rel)) {
                return;
            }
            auto* ui = RE::UI::GetSingleton();
            if (!ui) {
                Refuse("ui-singleton-unavailable");
                return;
            }
            ui->AddEventSink(MenuSink::GetSingleton());
            SKSE::log::info(
                "LAND texture v7 probe admitted lifecycle gate; waiting for main menu");
            // Always begin the bounded lifecycle-await task. The task checks
            // the current menu state, so a missed opening event cannot leave
            // the probe without a terminal outcome.
            QueueTick();
        }
    }

    bool InstallLandTextureSelectionProbeV7()
    {
        const auto mode = Environment("GRASS_ORACLE_MODE");
        if (!mode || *mode != kMode ||
            !ExactEnvironment(
                "GRASS_ORACLE_LAND_TEXTURE_MANIFEST_SHA256",
                kManifestSha256) ||
            !ExactEnvironment(
                "GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_ID",
                kArtifactId) ||
            !ExactEnvironment(
                "GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SHA256",
                kArtifactSha256) ||
            !ExactEnvironment(
                "GRASS_ORACLE_LAND_TEXTURE_CONTRACT",
                kContract) ||
            !ExactEnvironment(
                "GRASS_ORACLE_LAND_TEXTURE_PLUGIN",
                kPluginName)) {
            SKSE::log::critical(
                "LAND texture v7 probe refused: exact artifact contract is required");
            return false;
        }
        const auto size = Environment("GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SIZE");
        if (!size || *size != std::to_string(kArtifactSize)) {
            SKSE::log::critical(
                "LAND texture v7 probe refused: artifact size is not exact");
            return false;
        }
        const auto role = Environment("GRASS_ORACLE_LAND_TEXTURE_ROLE");
        const auto runId = Environment("GRASS_ORACLE_LAND_TEXTURE_RUN_ID");
        if (!role || !runId || *role != *runId || !ParseRepetition(*role, g_repetition)) {
            SKSE::log::critical(
                "LAND texture v7 probe refused: role must be exactly run-01, run-02, or run-03");
            return false;
        }
        g_runId = *runId;
        auto* messaging = SKSE::GetMessagingInterface();
        if (!messaging || !messaging->RegisterListener(MessageHandler)) {
            SKSE::log::critical(
                "LAND texture v7 probe refused: messaging listener registration failed");
            return false;
        }
        SKSE::log::info(
            "LAND texture v7 probe active: runtime=1.6.1170.0 contract={} artifact={} size={} run={}",
            kContract,
            kArtifactId,
            kArtifactSize,
            g_runId);
        return true;
    }
}
