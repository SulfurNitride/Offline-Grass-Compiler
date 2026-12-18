#include "ogc/NgioCollisionConfig.h"

#include <cstdint>
#include <cstdlib>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    bool Contains(
        const std::vector<std::string>& values,
        std::string_view wanted)
    {
        for (const auto& value : values) {
            if (value == wanted) {
                return true;
            }
        }
        return false;
    }

    ogc::NgioCollisionConfigResolution Resolve(std::string_view text)
    {
        return ogc::ResolveNgioCollisionConfig({ "fixture.ini", text });
    }

    void TestDefaultsAndProvenance()
    {
        const auto resolved = Resolve("");
        Require(static_cast<bool>(resolved), "empty input resolves defaults");
        Require(
            resolved.value.rayCastEnabled.declared &&
                resolved.value.rayCastEnabled.effective &&
                resolved.value.rayHeight.effective == 150.0F &&
                resolved.value.rayDepth.effective == 5.0F &&
                resolved.value.textureWidth.effective == 5.0F &&
                resolved.value.cliffsEnabled.effective,
            "pinned NGIO defaults are retained");
        Require(
            resolved.value.collisionLayerMask.effective ==
                ((1ull << 1u) | (1ull << 2u) | (1ull << 13u) |
                    (1ull << 20u) | (1ull << 31u)),
            "default collision layers become the expected mask");
        Require(
            resolved.value.cliffForms.effective ==
                std::string(ogc::kNgioDefaultCliffForms) &&
                resolved.value.cliffForms.effective.size() > 100u,
            "default cliff form list is not silently erased");
        Require(
            resolved.value.rayCastMode.declared == 1 &&
                resolved.value.rayCastMode.effective == 1 &&
                resolved.value.pinnedRayCastModeAssignmentDefect,
            "default mode and source defect metadata are explicit");
        Require(
            resolved.metadata.bytes == 0u &&
                resolved.metadata.parserContract ==
                    ogc::kNgioCollisionConfigParserContract &&
                resolved.metadata.parserVersion ==
                    ogc::kNgioCollisionConfigParserVersion &&
                resolved.metadata.sourceCommit ==
                    ogc::kNgioCollisionConfigSourceCommit &&
                !resolved.metadata.sha256.empty(),
            "resolver metadata is deterministic and source-pinned");
        Require(
            Contains(resolved.blockers, "grass-cliffs-enabled-is-unsupported") &&
                !Contains(resolved.blockers,
                    "effective-ray-cast-mode-is-not-normalized-capsule"),
            "default unsupported semantics are reported as blockers");
    }

    void TestCanonicalOverridesAndModeDefect()
    {
        const auto resolved = Resolve(
            "\xEF\xBB\xBF; canonical comments are whole-line\r\n"
            "[RayCastConfig]\r\n"
            "Ray-cast-enabled = false\r\n"
            "Ray-cast-height = 12.5\r\n"
            "Ray-cast-depth = 0\r\n"
            "Ray-cast-collision-layers = \"1, 2 + 2\t63\"\r\n"
            "Ray-cast-ignore-forms = \"ignored\"\r\n"
            "Ray-cast-texture-forms = texture\r\n"
            "Ray-cast-ignore-grass-forms = grass\r\n"
            "Ray-cast-texture-width = 0\r\n"
            "Grass-cliffs-enabled = 0\r\n"
            "Grass-cliffs-forms = \"\"\r\n"
            "Ray-cast-mode = 0\r\n"
            "Ray-cast-width = 0\r\n"
            "Ray-cast-width-multiplier = 0.3\r\n");
        Require(static_cast<bool>(resolved), "canonical overrides resolve");
        Require(
            !resolved.value.rayCastEnabled.effective &&
                resolved.value.rayHeight.effective == 12.5F &&
                resolved.value.rayDepth.effective == 0.0F &&
                resolved.value.collisionLayerMask.effective ==
                    ((1ull << 1u) | (1ull << 2u) | (1ull << 63u)) &&
                resolved.value.ignoredForms.effective == "ignored" &&
                resolved.value.cliffsEnabled.effective == false &&
                resolved.value.cliffForms.effective.empty(),
            "canonical whitespace, quotes, booleans, and layer separators resolve");
        Require(
            resolved.value.rayCastMode.declared == 0 &&
                resolved.value.rayCastMode.effective == 1 &&
                resolved.value.rayCastMode.declaredProvenance.line == 13u &&
                resolved.value.rayCastMode.effectiveProvenance.source ==
                    "pinned-ngio-default",
            "Ray-cast-mode assignment defect preserves declared/effective distinction");
        Require(
            Contains(resolved.blockers,
                "pinned-ray-cast-mode-assignment-defect") &&
                Contains(resolved.blockers,
                    "nonempty-ray-cast-ignore-forms-are-unsupported"),
            "override blockers are stable and explicit");
    }

    void TestFailuresAndCaps()
    {
        for (const auto text : {
                 "[RayCastConfig]\nRay-cast-collision-layers=64\n",
                 "[RayCastConfig]\nRay-cast-collision-layers=1 nope\n",
                 "[RayCastConfig]\nRay-cast-height=nan\n",
                 "[RayCastConfig]\nRay-cast-enabled=maybe\n",
                 "[RayCastConfig]\nRay-cast-mode=3\n",
                 "[RayCastConfig]\nRay-cast-depth=1\nRay-cast-depth=2\n",
                 "[RayCastConfig]\nRay-cast-depth\n",
                 "[RayCastConfig\n" }) {
            const auto result = Resolve(text);
            Require(
                result.status == ogc::NgioCollisionConfigStatus::invalidInput,
                "malformed and out-of-range config input is refused");
        }
        std::string invalidUtf8 = "[RayCastConfig]\nRay-cast-depth=1\n";
        invalidUtf8.push_back(static_cast<char>(0xC0));
        Require(
            Resolve(invalidUtf8).status ==
                ogc::NgioCollisionConfigStatus::invalidInput,
            "invalid UTF-8 is refused");
        std::string control = "[RayCastConfig]\nRay-cast-depth=1";
        control.push_back('\x01');
        Require(
            Resolve(control).status ==
                ogc::NgioCollisionConfigStatus::invalidInput,
            "unsupported control bytes are refused");
        std::string nul = "[RayCastConfig]\nRay-cast-depth=1";
        nul.push_back('\0');
        nul.push_back('\n');
        Require(
            Resolve(nul).status == ogc::NgioCollisionConfigStatus::invalidInput,
            "embedded NUL is refused");
        std::string oversized(ogc::kMaximumNgioCollisionConfigFileSize + 1u,
            'x');
        Require(
            Resolve(oversized).status ==
                ogc::NgioCollisionConfigStatus::invalidInput,
            "oversized text is refused before semantic parsing");
        std::string longLine = "[RayCastConfig]\nRay-cast-depth=";
        longLine.append(ogc::kMaximumNgioCollisionConfigLineLength, '1');
        Require(
            Resolve(longLine).status ==
                ogc::NgioCollisionConfigStatus::invalidInput,
            "oversized line is refused");
    }

    void TestConversionBoundaryAndFileLoad()
    {
        const auto canonical = Resolve(
            "[RayCastConfig]\n"
            "Ray-cast-enabled=true\n"
            "Ray-cast-height=150\n"
            "Ray-cast-depth=5\n"
            "Ray-cast-collision-layers=1 2\n"
            "Ray-cast-ignore-forms=\n"
            "Ray-cast-texture-forms=\n"
            "Ray-cast-ignore-grass-forms=\n"
            "Ray-cast-texture-width=0\n"
            "Grass-cliffs-enabled=false\n"
            "Grass-cliffs-forms=\n"
            "Ray-cast-mode=0\n"
            "Ray-cast-width=0\n"
            "Ray-cast-width-multiplier=0.3\n");
        Require(static_cast<bool>(canonical), "canonical legacy fixture resolves");
        const auto refused = ogc::ConvertNgioCollisionConfig(canonical.value);
        Require(
            !refused &&
                Contains(refused.blockers,
                    "pinned-ray-cast-mode-assignment-defect"),
            "file-only mode defect refuses normalized conversion");

        auto admitted = canonical.value;
        admitted.pinnedRayCastModeAssignmentDefect = false;
        admitted.rayCastMode.effective = 0;
        const auto converted = ogc::ConvertNgioCollisionConfig(admitted);
        Require(
            static_cast<bool>(converted) &&
                converted.settings.rayCastMode == ogc::NgioRayCastMode::legacyRay &&
                converted.settings.rayDepth == 5.0F &&
                converted.settings.rayHeight == 150.0F &&
                converted.settings.collisionLayerMask.has_value() &&
                converted.settings.collisionLayerMask == 6u,
            "only an explicitly resolved legacy normalized setting converts with diagnostic values");

        const auto capsuleConfig = Resolve(
            "[RayCastConfig]\n"
            "Ray-cast-enabled=true\n"
            "Ray-cast-height=150\n"
            "Ray-cast-depth=5\n"
            "Ray-cast-collision-layers=1 2\n"
            "Ray-cast-ignore-forms=\n"
            "Ray-cast-texture-forms=\n"
            "Ray-cast-ignore-grass-forms=\n"
            "Ray-cast-texture-width=0\n"
            "Grass-cliffs-enabled=false\n"
            "Grass-cliffs-forms=\n"
            "Ray-cast-mode=1\n"
            "Ray-cast-width=40\n"
            "Ray-cast-width-multiplier=0.3\n");
        Require(static_cast<bool>(capsuleConfig) &&
                    capsuleConfig.blockers.empty(),
            "canonical effective mode-one fixture has no conversion blockers");
        const auto capsule = ogc::ConvertNgioCollisionConfig(capsuleConfig.value);
        Require(static_cast<bool>(capsule) &&
                    capsule.settings.rayCastMode == ogc::NgioRayCastMode::capsule &&
                    capsule.settings.widthOverride == 40.0F,
                "effective mode one converts to normalized capsule settings");
        auto zeroMultiplier = capsuleConfig.value;
        zeroMultiplier.rayCastWidth.effective = 0.0F;
        zeroMultiplier.rayCastWidthMultiplier.effective = 0.0F;
        const auto zeroMultiplierResult =
            ogc::ConvertNgioCollisionConfig(zeroMultiplier);
        Require(!zeroMultiplierResult &&
                    Contains(zeroMultiplierResult.blockers,
                        "ray-cast-width-multiplier-is-invalid"),
            "mode-one fallback capsule rejects a zero width multiplier");
        auto boxConfig = capsuleConfig.value;
        boxConfig.pinnedRayCastModeAssignmentDefect = false;
        boxConfig.rayCastMode.effective = 2;
        const auto box = ogc::ConvertNgioCollisionConfig(boxConfig);
        Require(!box && Contains(box.blockers,
                    "effective-ray-cast-mode-is-not-normalized-capsule"),
                "effective mode two remains a fail-closed box refusal");
        const auto unresolvedDiagnostic =
            ogc::NgioCollisionRayDiagnosticValuesFromSettings(
                ogc::NgioCollisionSettings{});
        Require(
            unresolvedDiagnostic.rayDepth == 0.0F &&
                unresolvedDiagnostic.rayHeight == 0.0F &&
                !unresolvedDiagnostic.collisionLayerMask,
            "diagnostic value source preserves unresolved optionals safely");
        const auto resolvedDiagnostic =
            ogc::NgioCollisionRayDiagnosticValuesFromSettings(
                converted.settings);
        Require(
            resolvedDiagnostic.rayDepth == 5.0F &&
                resolvedDiagnostic.rayHeight == 150.0F &&
                resolvedDiagnostic.collisionLayerMask == 6u,
            "config-derived diagnostics use resolved settings values");

        const auto root = std::filesystem::temp_directory_path() /
            ("ogc-ngio-config-test-" + std::to_string(
                reinterpret_cast<std::uintptr_t>(&canonical)));
        std::error_code error;
        std::filesystem::create_directory(root, error);
        Require(!error, "create temporary config directory");
        const auto path = root / "GrassControl.ini";
        {
            std::ofstream stream(path, std::ios::binary);
            stream << "[RayCastConfig]\nRay-cast-mode=0\n";
        }
        const auto loaded = ogc::LoadExplicitNgioCollisionConfig(path);
        Require(
            static_cast<bool>(loaded) && loaded.metadata.path == path.string() &&
                loaded.metadata.bytes == 32u &&
                !loaded.metadata.sha256.empty(),
            "explicit regular file loading is bounded and hashed");
        const auto missing = ogc::LoadExplicitNgioCollisionConfig(
            root / "missing.ini");
        Require(
            missing.status == ogc::NgioCollisionConfigStatus::fileError,
            "missing explicit file is refused");
        const auto oversizedPath = root / "oversized.ini";
        {
            std::ofstream stream(oversizedPath, std::ios::binary);
            std::string block(4096u, 'x');
            for (std::size_t index = 0u;
                 index <= ogc::kMaximumNgioCollisionConfigFileSize /
                     block.size(); ++index) {
                stream.write(block.data(), static_cast<std::streamsize>(
                    block.size()));
            }
            stream.put('x');
        }
        const auto oversized = ogc::LoadExplicitNgioCollisionConfig(
            oversizedPath);
        Require(
            oversized.status == ogc::NgioCollisionConfigStatus::fileError,
            "oversized explicit file is refused before parsing");
        const auto directory = ogc::LoadExplicitNgioCollisionConfig(root);
        Require(
            directory.status == ogc::NgioCollisionConfigStatus::fileError,
            "directory input is refused as an unreadable config file");
        std::filesystem::remove_all(root, error);
    }

    void TestLoadOrderBoundFormLists()
    {
        const std::array headers{
            ogc::PluginHeader{ "Base.esm", ogc::PluginStyle::full, {} },
            ogc::PluginHeader{ "Light.esl", ogc::PluginStyle::small,
                { "Base.esm" } },
        };
        std::array indexes{
            ogc::PluginIndex{},
            ogc::PluginIndex{},
        };
        indexes[0].records.push_back({
            0x54415453u, 0x123456u, 0u });
        indexes[0].records.push_back({
            0x54415453u, 0x000ABCu, 0u });
        indexes[1].records.push_back({
            0x53415247u, 0xFE000800u, 0u });
        indexes[1].records.push_back({
            0x54415453u, 0xFE000010u, 0u });
        const auto resolver = ogc::FormIdResolver::Create(headers);
        Require(static_cast<bool>(resolver), "form-list fixture resolver creates");
        const std::array winners{
            ogc::ResolvedRecord{
                { "base.esm", 0x123456u }, 0u, 0u, false },
            ogc::ResolvedRecord{
                { "base.esm", 0x000ABCu }, 0u, 1u, false },
            ogc::ResolvedRecord{
                { "light.esl", 0x800u }, 1u, 0u, false },
            ogc::ResolvedRecord{
                { "light.esl", 0x10u }, 1u, 1u, false },
        };
        const auto winning = ogc::WinningRecordIndex::Create(
            winners, indexes, resolver.value);
        Require(static_cast<bool>(winning), "form-list fixture winning index creates");
        const auto config = Resolve(
            "[RayCastConfig]\n"
            "Ray-cast-enabled=true\n"
            "Ray-cast-mode=1\n"
            "Ray-cast-collision-layers=7\n"
            "Ray-cast-ignore-forms=123456:BASE.ESM;ABC:base.esm;123456:base.esm\n"
            "Ray-cast-ignore-grass-forms=FE000800:LIGHT.ESL\n"
            "Ray-cast-texture-forms=\n"
            "Ray-cast-texture-width=5\n"
            "Grass-cliffs-enabled=true\n"
            "Grass-cliffs-forms=10:Light.esl\n"
            "Ray-cast-width=0\n"
            "Ray-cast-width-multiplier=0.3\n");
        Require(static_cast<bool>(config), "bound fixture config resolves");
        const auto raw = ogc::ConvertNgioCollisionConfig(config.value);
        Require(!raw && Contains(raw.blockers,
            "nonempty-ray-cast-ignore-forms-are-unsupported"),
            "file-only conversion does not guess load order");
        auto emptyLists = config.value;
        emptyLists.ignoredForms.effective.clear();
        emptyLists.ignoredGrassForms.effective.clear();
        emptyLists.textureForms.effective.clear();
        emptyLists.cliffForms.effective.clear();
        emptyLists.cliffsEnabled.effective = false;
        emptyLists.textureWidth.effective = 5.0F;
        const auto inertTextureWidth = ogc::ConvertNgioCollisionConfig(
            emptyLists);
        Require(static_cast<bool>(inertTextureWidth),
            "nonzero texture width is inert when texture list is empty");
        auto bound = ogc::BindNgioCollisionConfig(
            config.value, headers, resolver.value, winning.value);
        Require(static_cast<bool>(bound), "load-order-bound lists convert");
        Require(bound.lists.size() == 4u &&
                bound.lists[0].inputEntries == 3u &&
                bound.lists[0].boundEntries == 2u,
            "binding reports input and exact-key dedup counts");
        Require(bound.value->IgnoredBases().size() == 2u &&
                bound.value->IgnoredBases()[0] ==
                    ogc::FormKey{ "base.esm", 0x000ABCu } &&
                bound.value->IgnoredBases()[1] ==
                    ogc::FormKey{ "base.esm", 0x123456u } &&
                bound.value->IgnoredGrass().front() ==
                    ogc::FormKey{ "light.esl", 0x800u } &&
                bound.value->CliffBases().front() ==
                    ogc::FormKey{ "light.esl", 0x10u } &&
                bound.value->View().textureWidth == 5.0F &&
                bound.value->View().cliffsEnabled,
            "bound settings expose normalized lists and inert texture width");
        auto moved = std::move(*bound.value);
        Require(moved.View().ignoredBases.size() == 2u &&
                moved.View().ignoredGrass.size() == 1u &&
                moved.View().cliffBases.size() == 1u,
            "moving bound settings rebinds all owned spans");

        // Header count is not a sufficient snapshot identity. Use two valid
        // no-master snapshots so the reordered case reaches descriptor
        // comparison rather than being rejected merely as an invalid load
        // order. The binding must fail before attempting to look up any of
        // the entries against the unrelated empty winning index.
        const std::array reorderableHeaders{
            ogc::PluginHeader{ "First.esm", ogc::PluginStyle::full, {} },
            ogc::PluginHeader{ "Second.esm", ogc::PluginStyle::full, {} },
        };
        const auto reorderableResolver = ogc::FormIdResolver::Create(
            reorderableHeaders);
        Require(static_cast<bool>(reorderableResolver),
            "same-count reorder baseline resolver creates");
        const std::array<ogc::ResolvedRecord, 0> noWinners{};
        const std::array<ogc::PluginIndex, 2> noIndexes{};
        const auto reorderableWinning = ogc::WinningRecordIndex::Create(
            noWinners, noIndexes, reorderableResolver.value);
        Require(static_cast<bool>(reorderableWinning),
            "same-count reorder baseline winning index creates");
        const std::array reorderedHeaders{
            reorderableHeaders[1], reorderableHeaders[0] };
        const auto reorderedResult = ogc::BindNgioCollisionConfig(
            config.value,
            reorderedHeaders,
            reorderableResolver.value,
            reorderableWinning.value);
        Require(!reorderedResult && !reorderedResult.value &&
                    Contains(reorderedResult.blockers,
                        "load-order-snapshot-mismatch"),
            "same-count reordered header snapshot is refused transactionally");

        auto alteredHeaders = headers;
        alteredHeaders[0].name = "Altered.esm";
        alteredHeaders[1].masters = { "Altered.esm" };
        const auto alteredResult = ogc::BindNgioCollisionConfig(
            config.value,
            alteredHeaders,
            resolver.value,
            winning.value);
        Require(!alteredResult && !alteredResult.value &&
                    Contains(alteredResult.blockers,
                        "load-order-snapshot-mismatch"),
            "same-count altered header snapshot is refused transactionally");

        // A winning index carrying a different, same-sized resolver snapshot
        // must not be allowed to bind against the caller's headers/resolver.
        auto otherHeaders = headers;
        otherHeaders[0].name = "Other.esm";
        otherHeaders[1].masters = { "Other.esm" };
        const auto otherResolver = ogc::FormIdResolver::Create(otherHeaders);
        Require(static_cast<bool>(otherResolver),
            "same-sized alternate resolver snapshot creates");
        const std::array otherWinners{
            ogc::ResolvedRecord{
                { "other.esm", 0x123456u }, 0u, 0u, false },
            ogc::ResolvedRecord{
                { "other.esm", 0x000ABCu }, 0u, 1u, false },
            winners[2],
            winners[3],
        };
        const auto otherWinning = ogc::WinningRecordIndex::Create(
            otherWinners, indexes, otherResolver.value);
        Require(static_cast<bool>(otherWinning),
            "same-sized alternate winning snapshot creates");
        const auto mismatchedWinningResult = ogc::BindNgioCollisionConfig(
            config.value, headers, resolver.value, otherWinning.value);
        Require(!mismatchedWinningResult && !mismatchedWinningResult.value &&
                    Contains(mismatchedWinningResult.blockers,
                        "load-order-snapshot-mismatch"),
            "same-sized alternate winning snapshot is refused transactionally");

        // The admission budget is measured in input entries before exact-key
        // deduplication. Use one live duplicate to exercise both the exact
        // boundary and the transactional overflow path without constructing
        // thousands of distinct records.
        auto budget = config.value;
        budget.ignoredForms.effective.clear();
        budget.ignoredForms.effective.reserve(
            ogc::kMaximumNgioCollisionFormListEntries * 14u);
        for (std::size_t index = 0u;
             index < ogc::kMaximumNgioCollisionFormListEntries; ++index) {
            if (index != 0u) {
                budget.ignoredForms.effective.push_back(';');
            }
            budget.ignoredForms.effective += "123456:base.esm";
        }
        const auto exactBudget = ogc::BindNgioCollisionConfig(
            budget, headers, resolver.value, winning.value);
        Require(static_cast<bool>(exactBudget) && exactBudget.value &&
                    exactBudget.value->IgnoredBases().size() == 1u &&
                    exactBudget.lists.front().inputEntries ==
                        ogc::kMaximumNgioCollisionFormListEntries,
            "exact form-list input budget admits and deduplicates deterministically");
        budget.ignoredForms.effective += ";123456:base.esm";
        const auto overBudget = ogc::BindNgioCollisionConfig(
            budget, headers, resolver.value, winning.value);
        Require(!overBudget && !overBudget.value &&
                    Contains(overBudget.blockers,
                        "form-list-resource-limit:Ray-cast-ignore-forms"),
            "form-list input budget overflow refuses without partial settings");

        auto fullMask = config.value;
        fullMask.ignoredForms.effective = "FF123456:base.esm";
        const auto masked = ogc::BindNgioCollisionConfig(
            fullMask, headers, resolver.value, winning.value);
        Require(static_cast<bool>(masked) &&
                masked.value->IgnoredBases().front() ==
                    ogc::FormKey{ "base.esm", 0x123456u },
            "full-plugin IDs use the verified 24-bit mask");

        auto missingRecord = config.value;
        missingRecord.ignoredForms.effective = "999999:base.esm";
        const auto missingRecordResult = ogc::BindNgioCollisionConfig(
            missingRecord, headers, resolver.value, winning.value);
        Require(!missingRecordResult && Contains(missingRecordResult.blockers,
            "form-list-missing-record:Ray-cast-ignore-forms[1]"),
            "missing winning record is refused with provenance");

        auto deletedIndexes = indexes;
        deletedIndexes[0].records[0].flags = 0x20u;
        const std::array deletedWinners{
            ogc::ResolvedRecord{
                { "base.esm", 0x123456u }, 0u, 0u, true },
            winners[1],
            winners[2],
            winners[3],
        };
        const auto deletedIndex = ogc::WinningRecordIndex::Create(
            deletedWinners, deletedIndexes, resolver.value);
        Require(static_cast<bool>(deletedIndex),
            "deleted form-list fixture winning index creates");
        auto deleted = config.value;
        deleted.ignoredForms.effective = "123456:base.esm";
        const auto deletedResult = ogc::BindNgioCollisionConfig(
            deleted, headers, resolver.value, deletedIndex.value);
        Require(!deletedResult && Contains(deletedResult.blockers,
            "form-list-deleted-record:Ray-cast-ignore-forms[1]"),
            "deleted winning record is refused with provenance");

        auto missingPlugin = config.value;
        missingPlugin.ignoredForms.effective = "123456:missing.esp";
        const auto missing = ogc::BindNgioCollisionConfig(
            missingPlugin, headers, resolver.value, winning.value);
        Require(!missing && Contains(missing.blockers,
            "form-list-missing-plugin:Ray-cast-ignore-forms[1]"),
            "missing plugin is a typed fail-closed blocker");
        auto malformed = config.value;
        malformed.ignoredForms.effective = "not-a-form";
        const auto malformedResult = ogc::BindNgioCollisionConfig(
            malformed, headers, resolver.value, winning.value);
        Require(!malformedResult && Contains(malformedResult.blockers,
            "form-list-malformed:Ray-cast-ignore-forms[1]"),
            "malformed form-list entry is refused with provenance");
        auto texture = config.value;
        texture.textureForms.effective = "10:Light.esl";
        const auto textureResult = ogc::BindNgioCollisionConfig(
            texture, headers, resolver.value, winning.value);
        Require(!textureResult && Contains(textureResult.blockers,
            "landscape-texture-sampling-unsupported"),
            "nonempty texture form list remains an explicit refusal");
    }
}

int main()
{
    TestDefaultsAndProvenance();
    TestCanonicalOverridesAndModeDefect();
    TestFailuresAndCaps();
    TestConversionBoundaryAndFileLoad();
    TestLoadOrderBoundFormLists();
    return EXIT_SUCCESS;
}
