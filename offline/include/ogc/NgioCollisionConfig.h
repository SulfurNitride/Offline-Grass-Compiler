#pragma once

#include "ogc/NgioCollisionSceneQuery.h"
#include "ogc/WinningRecordIndex.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    // This is deliberately a project parser contract, not a claim of
    // SimpleIni equivalence.  Only the documented canonical subset is
    // admitted by ResolveNgioCollisionConfig.
    inline constexpr std::string_view kNgioCollisionConfigParserContract =
        "ogc-ngio-grass-control-canonical-v1";
    inline constexpr std::string_view kNgioCollisionConfigParserVersion = "1";
    inline constexpr std::string_view kNgioCollisionConfigSourceCommit =
        "cae68b63291b221dc79d36dc2751da35735c3ed6";
    inline constexpr std::size_t kMaximumNgioCollisionConfigFileSize =
        1024u * 1024u;
    inline constexpr std::size_t kMaximumNgioCollisionConfigLineLength =
        4096u;
    inline constexpr std::size_t kMaximumNgioCollisionConfigLines = 65536u;
    inline constexpr std::size_t kMaximumNgioCollisionConfigKeys = 128u;
    inline constexpr std::size_t kMaximumNgioCollisionConfigPathLength =
        32768u;
    inline constexpr std::size_t kMaximumNgioCollisionConfigStringLength =
        4096u;

    inline constexpr std::string_view kNgioDefaultCollisionLayers =
        "1 2 13 20 31";
    inline constexpr std::string_view kNgioDefaultCliffForms =
        "13303:Skyrim.esm;B8D38:Skyrim.esm;5092D:Skyrim.esm;24E48:Skyrim.esm;B018B:Skyrim.esm;B018C:Skyrim.esm;56AD2:Skyrim.esm;10A7F5:Skyrim.esm;5B82C:Skyrim.esm;55A69:Skyrim.esm;5C164:Skyrim.esm;97065:Skyrim.esm;135E2:Skyrim.esm;BAD90:Skyrim.esm;4D709:Skyrim.esm;B018A:Skyrim.esm;B018D:Skyrim.esm;56AD5:Skyrim.esm;22763:Skyrim.esm;5B7E1:Skyrim.esm;D37C0:Skyrim.esm;55A6B:Skyrim.esm;8976D:Skyrim.esm;897C5:Skyrim.esm;16D5F:Skyrim.esm;50928:Skyrim.esm;3ACD3:Skyrim.esm;39A8E:Skyrim.esm;B0187:Skyrim.esm;B018E:Skyrim.esm;56ACD:Skyrim.esm;1EF4A:Skyrim.esm;5B7E2:Skyrim.esm;61924:Skyrim.esm;55A6D:Skyrim.esm;197C2:Skyrim.esm;5C107:Skyrim.esm;8976E:Skyrim.esm;56ADC:Skyrim.esm;60095:Skyrim.esm;B018F:Skyrim.esm;B0190:Skyrim.esm;58EF5:Skyrim.esm;8B025:Skyrim.esm;60096:Skyrim.esm;D37B7:Skyrim.esm;B8A78:Skyrim.esm;B9528:Skyrim.esm;13976:Skyrim.esm;46186:Skyrim.esm;4D715:Skyrim.esm;B425E:Skyrim.esm;B425F:Skyrim.esm;1EF3F:Skyrim.esm;56AD7:Skyrim.esm;5B887:Skyrim.esm;1EF3C:Skyrim.esm;61925:Skyrim.esm;6A8C8:Skyrim.esm;19845:Skyrim.esm;5C16E:Skyrim.esm;9707C:Skyrim.esm;8976F:Skyrim.esm;5092B:Skyrim.esm;13A5B:Skyrim.esm;BC5CB:Skyrim.esm;6E0DD:Skyrim.esm;56AD8:Skyrim.esm;1EF4B:Skyrim.esm;5B7DE:Skyrim.esm;61923:Skyrim.esm;6A8C9:Skyrim.esm;19856:Skyrim.esm;659EE:Skyrim.esm;50931:Skyrim.esm;B0189:Skyrim.esm;98BE2:Skyrim.esm;998C9:Skyrim.esm;13974:Skyrim.esm;DFA3A:Skyrim.esm;42A88:Skyrim.esm;39B63:Skyrim.esm;B0188:Skyrim.esm;B0191:Skyrim.esm;56AD9:Skyrim.esm;D1EC2:Skyrim.esm;5B7E3:Skyrim.esm;D1EC3:Skyrim.esm;8A03E:Skyrim.esm;19885:Skyrim.esm;43947:Skyrim.esm;8976C:Skyrim.esm;897C6:Skyrim.esm";

    struct NgioCollisionConfigProvenance
    {
        std::string source{ "pinned-ngio-default" };
        std::optional<std::size_t> line;

        [[nodiscard]] bool operator==(
            const NgioCollisionConfigProvenance&) const = default;
    };

    template <class T>
    struct NgioCollisionSourcedSetting
    {
        T declared{};
        T effective{};
        NgioCollisionConfigProvenance declaredProvenance;
        NgioCollisionConfigProvenance effectiveProvenance;

        [[nodiscard]] bool operator==(
            const NgioCollisionSourcedSetting&) const = default;
    };

    struct NgioCollisionConfig
    {
        NgioCollisionSourcedSetting<bool> rayCastEnabled;
        NgioCollisionSourcedSetting<float> rayHeight;
        NgioCollisionSourcedSetting<float> rayDepth;
        NgioCollisionSourcedSetting<std::string> collisionLayers;
        NgioCollisionSourcedSetting<std::uint64_t> collisionLayerMask;
        NgioCollisionSourcedSetting<std::string> ignoredForms;
        NgioCollisionSourcedSetting<std::string> textureForms;
        NgioCollisionSourcedSetting<std::string> ignoredGrassForms;
        NgioCollisionSourcedSetting<float> textureWidth;
        NgioCollisionSourcedSetting<bool> cliffsEnabled;
        NgioCollisionSourcedSetting<std::string> cliffForms;
        NgioCollisionSourcedSetting<std::int32_t> rayCastMode;
        NgioCollisionSourcedSetting<float> rayCastWidth;
        NgioCollisionSourcedSetting<float> rayCastWidthMultiplier;

        // Config.cpp reads Ray-cast-mode into
        // EnsureMaxGrassTypesPerTextureSetting. Consequently the declared
        // value can differ from the pinned-source-effective value. This flag
        // is always true for the audited source and is intentionally exposed.
        bool pinnedRayCastModeAssignmentDefect{ true };

        [[nodiscard]] bool operator==(
            const NgioCollisionConfig&) const = default;
    };

    struct NgioCollisionConfigInput
    {
        std::string sourcePath;
        std::string_view text;
    };

    enum class NgioCollisionConfigStatus : std::uint8_t
    {
        ready,
        invalidInput,
        fileError,
        unsupported,
        allocationFailure,
    };

    struct NgioCollisionConfigMetadata
    {
        std::string path;
        std::size_t bytes{};
        std::string sha256;
        std::string parserContract{
            kNgioCollisionConfigParserContract };
        std::string parserVersion{ kNgioCollisionConfigParserVersion };
        std::string sourceCommit{ kNgioCollisionConfigSourceCommit };

        [[nodiscard]] bool operator==(
            const NgioCollisionConfigMetadata&) const = default;
    };

    struct NgioCollisionConfigResolution
    {
        NgioCollisionConfigStatus status{
            NgioCollisionConfigStatus::invalidInput };
        NgioCollisionConfig value;
        NgioCollisionConfigMetadata metadata;
        std::vector<std::string> blockers;
        std::string error;
        std::optional<std::size_t> errorLine;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NgioCollisionConfigStatus::ready;
        }
    };

    struct NgioCollisionConfigConversionResult
    {
        NgioCollisionConfigStatus status{
            NgioCollisionConfigStatus::unsupported };
        NgioCollisionSettings settings;
        std::vector<std::string> blockers;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NgioCollisionConfigStatus::ready;
        }
    };

    // Form-list text is parsed as part of the early, file-only config
    // boundary.  Binding is deliberately a later operation: it requires the
    // explicit plugin-header/load-order snapshot and the winning-record
    // index.  These limits keep a hostile INI from turning binding into an
    // unbounded allocation or scan.
    inline constexpr std::size_t kMaximumNgioCollisionFormListEntries =
        4096u;

    struct NgioCollisionConfigBindingResult;

    enum class NgioCollisionFormListKind : std::uint8_t
    {
        ignoredBases,
        ignoredGrass,
        ignoredTextures,
        cliffBases,
    };

    struct NgioCollisionFormListBindingSummary
    {
        NgioCollisionFormListKind kind{
            NgioCollisionFormListKind::ignoredBases };
        std::string setting;
        std::size_t inputEntries{};
        std::size_t boundEntries{};
        std::string provenance;
        std::optional<std::size_t> line;
    };

    // Owns every FormKey referenced by the settings view.  The custom move
    // operations rebind spans after vector ownership moves, so callers may
    // safely move the result before handing View() to a scene query.
    class NgioBoundCollisionSettings final
    {
    public:
        NgioBoundCollisionSettings() = default;
        NgioBoundCollisionSettings(const NgioBoundCollisionSettings&) =
            delete;
        NgioBoundCollisionSettings& operator=(
            const NgioBoundCollisionSettings&) = delete;
        NgioBoundCollisionSettings(NgioBoundCollisionSettings&&) noexcept;
        NgioBoundCollisionSettings& operator=(
            NgioBoundCollisionSettings&&) noexcept;

        [[nodiscard]] const NgioCollisionSettings& View() const noexcept;
        [[nodiscard]] const std::vector<FormKey>& IgnoredBases()
            const noexcept;
        [[nodiscard]] const std::vector<FormKey>& IgnoredGrass()
            const noexcept;
        [[nodiscard]] const std::vector<FormKey>& IgnoredTextures()
            const noexcept;
        [[nodiscard]] const std::vector<FormKey>& CliffBases()
            const noexcept;

    private:
        friend NgioCollisionConfigBindingResult
            BindNgioCollisionConfig(
                const NgioCollisionConfig&,
                std::span<const PluginHeader>,
                const FormIdResolver&,
                const WinningRecordIndex&);

        void Rebind() const noexcept;

        mutable NgioCollisionSettings settings_;
        std::vector<FormKey> ignoredBases_;
        std::vector<FormKey> ignoredGrass_;
        std::vector<FormKey> ignoredTextures_;
        std::vector<FormKey> cliffBases_;
    };

    struct NgioCollisionConfigBindingResult
    {
        NgioCollisionConfigStatus status{
            NgioCollisionConfigStatus::unsupported };
        std::optional<NgioBoundCollisionSettings> value;
        std::vector<NgioCollisionFormListBindingSummary> lists;
        std::vector<std::string> blockers;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NgioCollisionConfigStatus::ready &&
                value.has_value();
        }
    };

    // Diagnostic emitters consume the resolved settings rather than the CLI
    // optionals. Preserve an unresolved mask as an optional all the way to
    // serialization so a future config path cannot force a dereference.
    struct NgioCollisionRayDiagnosticValues
    {
        float rayDepth{};
        float rayHeight{};
        std::optional<std::uint64_t> collisionLayerMask;
    };

    [[nodiscard]] NgioCollisionRayDiagnosticValues
        NgioCollisionRayDiagnosticValuesFromSettings(
            const NgioCollisionSettings& settings) noexcept;

    // Resolves only the strict canonical [RayCastConfig] subset. Comments are
    // whole-line ';' or '#' comments, section/key spelling is exact, values
    // have optional surrounding double quotes, and duplicate recognized keys
    // are rejected. Unknown sections and keys are ignored as in the source
    // read list, but malformed recognized-section lines are refused.
    [[nodiscard]] NgioCollisionConfigResolution ResolveNgioCollisionConfig(
        const NgioCollisionConfigInput& input);

    // Reads one caller-selected regular file. No Data/SKSE/Plugins discovery
    // or mod-manager/profile inspection is performed.
    [[nodiscard]] NgioCollisionConfigResolution
        LoadExplicitNgioCollisionConfig(const std::filesystem::path& path);

    // Converts only settings whose pinned-source-effective semantics fit the
    // normalized capsule provider. A nonempty blocker list is a deterministic
    // refusal; it is never downgraded to a legacy ray.
    [[nodiscard]] NgioCollisionConfigConversionResult
        ConvertNgioCollisionConfig(const NgioCollisionConfig& config);

    // Resolves the strict project FormID-list subset against the supplied
    // explicit load order.  FormKeys are origin keys from the winning-record
    // snapshot; deleted/missing records and malformed entries are refusals,
    // never silently dropped. The binder also requires the supplied headers,
    // resolver, and winning-record index to carry the same exact nonempty
    // SnapshotDescriptor; plugin-count equality is not sufficient.
    [[nodiscard]] NgioCollisionConfigBindingResult
        BindNgioCollisionConfig(
            const NgioCollisionConfig& config,
            std::span<const PluginHeader> plugins,
            const FormIdResolver& resolver,
            const WinningRecordIndex& winningRecords);

    [[nodiscard]] std::string NgioCollisionConfigStatusText(
        NgioCollisionConfigStatus status);
}
