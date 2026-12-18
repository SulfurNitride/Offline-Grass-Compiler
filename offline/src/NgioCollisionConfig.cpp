#include "ogc/NgioCollisionConfig.h"

#include "ogc/GrassSettings.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <fstream>
#include <limits>
#include <new>
#include <system_error>
#include <utility>

namespace ogc
{
    namespace
    {
        constexpr float kDefaultWidthMultiplier = 0.3F;
        constexpr float kMaximumSetting = 1000000.0F;

        [[nodiscard]] NgioCollisionConfigProvenance DefaultProvenance()
        {
            return { "pinned-ngio-default", std::nullopt };
        }

        template <class T>
        [[nodiscard]] NgioCollisionSourcedSetting<T> DefaultSetting(T value)
        {
            const auto provenance = DefaultProvenance();
            return { value, value, provenance, provenance };
        }

        [[nodiscard]] std::uint64_t CollisionLayerMask(
            std::string_view text,
            std::string& error)
        {
            std::uint64_t mask = 0u;
            std::size_t tokenCount = 0u;
            std::size_t position = 0u;
            while (position < text.size()) {
                while (position < text.size() &&
                    (text[position] == ' ' || text[position] == '\t' ||
                        text[position] == ',' || text[position] == '+')) {
                    ++position;
                }
                if (position == text.size()) {
                    break;
                }
                const auto start = position;
                while (position < text.size() && text[position] != ' ' &&
                    text[position] != '\t' && text[position] != ',' &&
                    text[position] != '+') {
                    ++position;
                }
                const auto token = text.substr(start, position - start);
                std::int64_t layer = 0;
                const auto parsed = std::from_chars(
                    token.data(), token.data() + token.size(), layer);
                if (parsed.ec != std::errc{} ||
                    parsed.ptr != token.data() + token.size() ||
                    layer < 0 || layer > 63) {
                    error = "Ray-cast-collision-layers contains a malformed "
                        "or out-of-range token";
                    return 0u;
                }
                ++tokenCount;
                mask |= static_cast<std::uint64_t>(1u) <<
                    static_cast<unsigned>(layer);
            }
            if (tokenCount == 0u) {
                error = "Ray-cast-collision-layers must contain at least one "
                    "layer token";
                return 0u;
            }
            return mask;
        }

        [[nodiscard]] bool IsUtf8(std::string_view text) noexcept
        {
            for (std::size_t index = 0u; index < text.size();) {
                const auto first = static_cast<unsigned char>(text[index]);
                if (first <= 0x7Fu) {
                    if ((first < 0x20u && first != '\t' && first != '\r' &&
                            first != '\n') || first == 0x7Fu) {
                        return false;
                    }
                    ++index;
                    continue;
                }
                std::size_t count = 0u;
                std::uint32_t codePoint = 0u;
                std::uint32_t minimum = 0u;
                if (first >= 0xC2u && first <= 0xDFu) {
                    count = 2u;
                    codePoint = first & 0x1Fu;
                    minimum = 0x80u;
                }
                else if (first >= 0xE0u && first <= 0xEFu) {
                    count = 3u;
                    codePoint = first & 0x0Fu;
                    minimum = 0x800u;
                }
                else if (first >= 0xF0u && first <= 0xF4u) {
                    count = 4u;
                    codePoint = first & 0x07u;
                    minimum = 0x10000u;
                }
                else {
                    return false;
                }
                if (index + count > text.size()) {
                    return false;
                }
                for (std::size_t offset = 1u; offset < count; ++offset) {
                    const auto next = static_cast<unsigned char>(
                        text[index + offset]);
                    if ((next & 0xC0u) != 0x80u) {
                        return false;
                    }
                    codePoint = (codePoint << 6u) | (next & 0x3Fu);
                }
                if (codePoint < minimum || codePoint > 0x10FFFFu ||
                    (codePoint >= 0xD800u && codePoint <= 0xDFFFu)) {
                    return false;
                }
                index += count;
            }
            return true;
        }

        [[nodiscard]] std::string_view Trim(std::string_view value) noexcept
        {
            const auto isSpace = [](char character) noexcept {
                return character == ' ' || character == '\t' ||
                    character == '\r';
            };
            while (!value.empty() && isSpace(value.front())) {
                value.remove_prefix(1u);
            }
            while (!value.empty() && isSpace(value.back())) {
                value.remove_suffix(1u);
            }
            return value;
        }

        [[nodiscard]] bool Unquote(
            std::string_view input,
            std::string_view& output) noexcept
        {
            input = Trim(input);
            if (input.empty() || input.front() != '"') {
                output = input;
                return input.find('"') == std::string_view::npos;
            }
            if (input.size() < 2u || input.back() != '"') {
                return false;
            }
            input.remove_prefix(1u);
            input.remove_suffix(1u);
            if (input.find('"') != std::string_view::npos) {
                return false;
            }
            output = input;
            return true;
        }

        template <class T>
        [[nodiscard]] bool ParseNumber(
            std::string_view text,
            T& value) noexcept
        {
            const auto parsed = std::from_chars(
                text.data(), text.data() + text.size(), value);
            return !text.empty() && parsed.ec == std::errc{} &&
                parsed.ptr == text.data() + text.size();
        }

        [[nodiscard]] bool ParseBoolean(
            std::string_view text,
            bool& value) noexcept
        {
            if (text == "true" || text == "1") {
                value = true;
                return true;
            }
            if (text == "false" || text == "0") {
                value = false;
                return true;
            }
            return false;
        }

        [[nodiscard]] NgioCollisionConfig Defaults()
        {
            NgioCollisionConfig config;
            config.rayCastEnabled = DefaultSetting(true);
            config.rayHeight = DefaultSetting(150.0F);
            config.rayDepth = DefaultSetting(5.0F);
            config.collisionLayers = DefaultSetting(
                std::string(kNgioDefaultCollisionLayers));
            std::string maskError;
            const auto mask = CollisionLayerMask(
                kNgioDefaultCollisionLayers, maskError);
            config.collisionLayerMask = DefaultSetting(mask);
            config.ignoredForms = DefaultSetting(std::string{});
            config.textureForms = DefaultSetting(std::string{});
            config.ignoredGrassForms = DefaultSetting(std::string{});
            config.textureWidth = DefaultSetting(5.0F);
            config.cliffsEnabled = DefaultSetting(true);
            config.cliffForms = DefaultSetting(
                std::string(kNgioDefaultCliffForms));
            config.rayCastMode = DefaultSetting(static_cast<std::int32_t>(1));
            config.rayCastWidth = DefaultSetting(0.0F);
            config.rayCastWidthMultiplier = DefaultSetting(
                kDefaultWidthMultiplier);
            return config;
        }

        template <class T>
        void Apply(
            NgioCollisionSourcedSetting<T>& destination,
            T value,
            const NgioCollisionConfigInput& input,
            std::size_t line)
        {
            const NgioCollisionConfigProvenance provenance{
                input.sourcePath,
                line,
            };
            destination.declared = value;
            destination.effective = value;
            destination.declaredProvenance = provenance;
            destination.effectiveProvenance = provenance;
        }

        void ApplyMode(
            NgioCollisionConfig& config,
            std::int32_t value,
            const NgioCollisionConfigInput& input,
            std::size_t line)
        {
            const NgioCollisionConfigProvenance declaredProvenance{
                input.sourcePath,
                line,
            };
            config.rayCastMode.declared = value;
            config.rayCastMode.declaredProvenance = declaredProvenance;
            // Config.cpp:70 reads this key into
            // EnsureMaxGrassTypesPerTextureSetting. RayCastMode therefore
            // remains the Config.h default, rather than taking `value`.
            config.rayCastMode.effective = 1;
            config.rayCastMode.effectiveProvenance =
                DefaultProvenance();
        }

        void ParseFailure(
            NgioCollisionConfigResolution& result,
            std::string message,
            std::size_t line)
        {
            result.status = NgioCollisionConfigStatus::invalidInput;
            result.error = std::move(message);
            result.errorLine = line;
        }

        [[nodiscard]] bool IsRecognizedKey(std::string_view key) noexcept
        {
            return key == "Ray-cast-enabled" ||
                key == "Ray-cast-height" || key == "Ray-cast-depth" ||
                key == "Ray-cast-collision-layers" ||
                key == "Ray-cast-ignore-forms" ||
                key == "Ray-cast-texture-forms" ||
                key == "Ray-cast-ignore-grass-forms" ||
                key == "Ray-cast-texture-width" ||
                key == "Grass-cliffs-enabled" ||
                key == "Grass-cliffs-forms" || key == "Ray-cast-mode" ||
                key == "Ray-cast-width" ||
                key == "Ray-cast-width-multiplier";
        }

        [[nodiscard]] std::vector<std::string> ConversionBlockers(
            const NgioCollisionConfig& config)
        {
            std::vector<std::string> blockers;
            const auto add = [&blockers](std::string_view blocker) {
                blockers.emplace_back(blocker);
            };
            if (config.pinnedRayCastModeAssignmentDefect &&
                config.rayCastMode.declared != config.rayCastMode.effective) {
                add("pinned-ray-cast-mode-assignment-defect");
            }
            if (config.rayCastMode.effective != 0) {
                if (config.rayCastMode.effective != 1) {
                    add("effective-ray-cast-mode-is-not-normalized-capsule");
                }
            }
            if (!std::isfinite(config.rayHeight.effective) ||
                config.rayHeight.effective <= 0.0F ||
                config.rayHeight.effective > kMaximumSetting) {
                add("ray-cast-height-is-invalid");
            }
            if (!std::isfinite(config.rayDepth.effective) ||
                config.rayDepth.effective < 0.0F ||
                config.rayDepth.effective > kMaximumSetting) {
                add("ray-cast-depth-is-invalid");
            }
            if (!config.rayCastEnabled.effective) {
                add("ray-cast-disabled-is-unsupported");
            }
            // A nonempty cliff list and the enabled flag are admitted only by
            // the later load-order-bound binder.  Retain the file-only
            // blocker for the pinned default (which has no bound snapshot)
            // and for an enabled empty list, where no cliff identity exists.
            if (config.cliffsEnabled.effective &&
                (config.cliffForms.effective.empty() ||
                 config.cliffsEnabled.effectiveProvenance.source ==
                     "pinned-ngio-default")) {
                add("grass-cliffs-enabled-is-unsupported");
            }
            if (!config.ignoredForms.effective.empty()) {
                add("nonempty-ray-cast-ignore-forms-are-unsupported");
            }
            if (!config.textureForms.effective.empty()) {
                add("nonempty-ray-cast-texture-forms-are-unsupported");
            }
            if (!config.ignoredGrassForms.effective.empty()) {
                add("nonempty-ray-cast-ignore-grass-forms-are-unsupported");
            }
            if (!config.cliffForms.effective.empty()) {
                add("nonempty-grass-cliffs-forms-are-unsupported");
            }
            if (config.textureWidth.effective != 0.0F &&
                !config.textureForms.effective.empty()) {
                add("nonzero-ray-cast-texture-width-is-unsupported");
            }
            if (!std::isfinite(config.textureWidth.effective) ||
                config.textureWidth.effective < 0.0F ||
                config.textureWidth.effective > kMaximumSetting) {
                add("ray-cast-texture-width-is-invalid");
            }
            if (!std::isfinite(config.rayCastWidth.effective) ||
                config.rayCastWidth.effective < 0.0F ||
                config.rayCastWidth.effective > kMaximumSetting) {
                add("ray-cast-width-is-invalid");
            }
            if (!std::isfinite(config.rayCastWidthMultiplier.effective) ||
                config.rayCastWidthMultiplier.effective < 0.0F ||
                config.rayCastWidthMultiplier.effective > kMaximumSetting ||
                (config.rayCastMode.effective == 1 &&
                    config.rayCastWidth.effective == 0.0F &&
                    config.rayCastWidthMultiplier.effective <= 0.0F)) {
                add("ray-cast-width-multiplier-is-invalid");
            }
            if (config.collisionLayerMask.effective == 0u) {
                add("collision-layer-mask-is-empty");
            }
            return blockers;
        }

        [[nodiscard]] NgioCollisionConfigResolution FileFailure(
            NgioCollisionConfigStatus status,
            const std::filesystem::path& path,
            std::string message)
        {
            NgioCollisionConfigResolution result;
            result.status = status;
            result.value = Defaults();
            result.metadata.path = path.string();
            result.error = std::move(message);
            return result;
        }
    }

    NgioCollisionConfigResolution ResolveNgioCollisionConfig(
        const NgioCollisionConfigInput& input)
    {
        try {
            NgioCollisionConfigResolution result;
            result.status = NgioCollisionConfigStatus::ready;
            result.value = Defaults();
            result.metadata.path = input.sourcePath;
            result.metadata.bytes = input.text.size();
            if (input.sourcePath.size() >
                kMaximumNgioCollisionConfigPathLength) {
                ParseFailure(
                    result,
                    "GrassControl source path exceeds the configured byte limit",
                    0u);
                return result;
            }
            if (input.text.size() > kMaximumNgioCollisionConfigFileSize) {
                ParseFailure(
                    result,
                    "GrassControl input exceeds the 1 MiB safety limit",
                    0u);
                return result;
            }
            result.metadata.sha256 = ComputeSha256(std::as_bytes(
                std::span(input.text.data(), input.text.size())));
            if (input.text.find('\0') != std::string_view::npos) {
                ParseFailure(
                    result,
                    "GrassControl input contains an embedded NUL byte",
                    0u);
                return result;
            }
            if (!IsUtf8(input.text)) {
                ParseFailure(
                    result,
                    "GrassControl input is not valid UTF-8",
                    0u);
                return result;
            }

            std::string_view text = input.text;
            if (text.size() >= 3u &&
                static_cast<unsigned char>(text[0]) == 0xEFu &&
                static_cast<unsigned char>(text[1]) == 0xBBu &&
                static_cast<unsigned char>(text[2]) == 0xBFu) {
                text.remove_prefix(3u);
            }
            bool inRayCastSection = false;
            std::vector<bool> seen(13u, false);
            std::size_t offset = 0u;
            std::size_t lineNumber = 0u;
            std::size_t keyCount = 0u;
            while (offset < text.size()) {
                ++lineNumber;
                if (lineNumber > kMaximumNgioCollisionConfigLines) {
                    ParseFailure(result,
                        "GrassControl input exceeds the line-count limit",
                        lineNumber);
                    return result;
                }
                const auto newline = text.find('\n', offset);
                const auto rawLine = text.substr(
                    offset,
                    newline == std::string_view::npos ?
                        text.size() - offset : newline - offset);
                if (rawLine.size() > kMaximumNgioCollisionConfigLineLength) {
                    ParseFailure(
                        result,
                        "GrassControl input line exceeds the 4096-byte limit",
                        lineNumber);
                    return result;
                }
                const auto line = Trim(rawLine);
                if (line.empty() || line.front() == ';' || line.front() == '#') {
                    // no-op
                }
                else if (line.front() == '[') {
                    if (line.size() < 2u || line.back() != ']') {
                        ParseFailure(result, "malformed INI section header",
                            lineNumber);
                        return result;
                    }
                    const auto section = Trim(line.substr(1u,
                        line.size() - 2u));
                    inRayCastSection = section == "RayCastConfig";
                }
                else if (inRayCastSection) {
                    const auto separator = line.find('=');
                    if (separator == std::string_view::npos) {
                        ParseFailure(result,
                            "RayCastConfig line has no key/value separator",
                            lineNumber);
                        return result;
                    }
                    const auto key = Trim(line.substr(0u, separator));
                    const auto rawValue = Trim(line.substr(separator + 1u));
                    if (key.empty()) {
                        ParseFailure(result, "RayCastConfig key is empty",
                            lineNumber);
                        return result;
                    }
                    if (!IsRecognizedKey(key)) {
                        // The pinned source only reads a fixed key list.
                    }
                    else {
                        ++keyCount;
                        if (keyCount > kMaximumNgioCollisionConfigKeys) {
                            ParseFailure(result,
                                "GrassControl recognized key count exceeds the "
                                "configured limit", lineNumber);
                            return result;
                        }
                        std::size_t keyIndex = 0u;
                        if (key == "Ray-cast-enabled") keyIndex = 0u;
                        else if (key == "Ray-cast-height") keyIndex = 1u;
                        else if (key == "Ray-cast-depth") keyIndex = 2u;
                        else if (key == "Ray-cast-collision-layers") keyIndex = 3u;
                        else if (key == "Ray-cast-ignore-forms") keyIndex = 4u;
                        else if (key == "Ray-cast-texture-forms") keyIndex = 5u;
                        else if (key == "Ray-cast-ignore-grass-forms") keyIndex = 6u;
                        else if (key == "Ray-cast-texture-width") keyIndex = 7u;
                        else if (key == "Grass-cliffs-enabled") keyIndex = 8u;
                        else if (key == "Grass-cliffs-forms") keyIndex = 9u;
                        else if (key == "Ray-cast-mode") keyIndex = 10u;
                        else if (key == "Ray-cast-width") keyIndex = 11u;
                        else keyIndex = 12u;
                        if (seen[keyIndex]) {
                            ParseFailure(result,
                                "duplicate RayCastConfig setting: " +
                                    std::string(key), lineNumber);
                            return result;
                        }
                        seen[keyIndex] = true;
                        std::string_view value;
                        if (!Unquote(rawValue, value)) {
                            ParseFailure(result,
                                "malformed quoted value for " +
                                    std::string(key), lineNumber);
                            return result;
                        }
                        if (value.size() > kMaximumNgioCollisionConfigStringLength) {
                            ParseFailure(result,
                                "GrassControl setting value exceeds the 4096-byte "
                                "limit", lineNumber);
                            return result;
                        }
                        if (key == "Ray-cast-enabled" ||
                            key == "Grass-cliffs-enabled") {
                            bool parsed = false;
                            if (!ParseBoolean(value, parsed)) {
                                ParseFailure(result,
                                    "invalid boolean for " + std::string(key),
                                    lineNumber);
                                return result;
                            }
                            if (key == "Ray-cast-enabled") {
                                Apply(result.value.rayCastEnabled, parsed,
                                    input, lineNumber);
                            }
                            else {
                                Apply(result.value.cliffsEnabled, parsed,
                                    input, lineNumber);
                            }
                        }
                        else if (key == "Ray-cast-collision-layers") {
                            std::string layerError;
                            const auto mask = CollisionLayerMask(value,
                                layerError);
                            if (!layerError.empty()) {
                                ParseFailure(result, std::move(layerError),
                                    lineNumber);
                                return result;
                            }
                            Apply(result.value.collisionLayers,
                                std::string(value), input, lineNumber);
                            Apply(result.value.collisionLayerMask, mask,
                                input, lineNumber);
                        }
                        else if (key == "Ray-cast-ignore-forms") {
                            Apply(result.value.ignoredForms,
                                std::string(value), input, lineNumber);
                        }
                        else if (key == "Ray-cast-texture-forms") {
                            Apply(result.value.textureForms,
                                std::string(value), input, lineNumber);
                        }
                        else if (key == "Ray-cast-ignore-grass-forms") {
                            Apply(result.value.ignoredGrassForms,
                                std::string(value), input, lineNumber);
                        }
                        else if (key == "Grass-cliffs-forms") {
                            Apply(result.value.cliffForms,
                                std::string(value), input, lineNumber);
                        }
                        else if (key == "Ray-cast-height" ||
                            key == "Ray-cast-depth" ||
                            key == "Ray-cast-texture-width" ||
                            key == "Ray-cast-width" ||
                            key == "Ray-cast-width-multiplier") {
                            float parsed = 0.0F;
                            if (!ParseNumber(value, parsed) ||
                                !std::isfinite(parsed) || parsed < 0.0F ||
                                parsed > kMaximumSetting ||
                                (key == "Ray-cast-height" && parsed <= 0.0F)) {
                                ParseFailure(result,
                                    "invalid finite range for " +
                                        std::string(key), lineNumber);
                                return result;
                            }
                            if (key == "Ray-cast-height") {
                                Apply(result.value.rayHeight, parsed, input,
                                    lineNumber);
                            }
                            else if (key == "Ray-cast-depth") {
                                Apply(result.value.rayDepth, parsed, input,
                                    lineNumber);
                            }
                            else if (key == "Ray-cast-texture-width") {
                                Apply(result.value.textureWidth, parsed, input,
                                    lineNumber);
                            }
                            else if (key == "Ray-cast-width") {
                                Apply(result.value.rayCastWidth, parsed, input,
                                    lineNumber);
                            }
                            else {
                                Apply(result.value.rayCastWidthMultiplier,
                                    parsed, input, lineNumber);
                            }
                        }
                        else {
                            std::int32_t parsed = 0;
                            if (!ParseNumber(value, parsed) || parsed < 0 ||
                                parsed > 2) {
                                ParseFailure(result,
                                    "invalid Ray-cast-mode; expected 0, 1, or 2",
                                    lineNumber);
                                return result;
                            }
                            ApplyMode(result.value, parsed, input, lineNumber);
                        }
                    }
                }
                if (newline == std::string_view::npos) {
                    break;
                }
                offset = newline + 1u;
            }
            result.blockers = ConversionBlockers(result.value);
            return result;
        }
        catch (const std::bad_alloc&) {
            NgioCollisionConfigResolution result;
            result.status = NgioCollisionConfigStatus::allocationFailure;
            result.error = "GrassControl configuration allocation failure";
            return result;
        }
    }

    NgioCollisionConfigResolution LoadExplicitNgioCollisionConfig(
        const std::filesystem::path& path)
    {
        try {
            if (path.empty()) {
                return FileFailure(
                    NgioCollisionConfigStatus::fileError,
                    path,
                    "GrassControl configuration path is empty");
            }
            if (path.string().size() > kMaximumNgioCollisionConfigPathLength) {
                return FileFailure(
                    NgioCollisionConfigStatus::fileError,
                    path,
                    "GrassControl configuration path exceeds the configured byte limit");
            }
            std::error_code statusError;
            const auto status = std::filesystem::symlink_status(path,
                statusError);
            if (statusError || !std::filesystem::is_regular_file(status)) {
                return FileFailure(
                    NgioCollisionConfigStatus::fileError,
                    path,
                    "GrassControl configuration is not a regular file");
            }
            std::error_code sizeError;
            const auto fileSize = std::filesystem::file_size(path, sizeError);
            if (sizeError || fileSize > kMaximumNgioCollisionConfigFileSize ||
                fileSize > static_cast<std::uintmax_t>(
                    (std::numeric_limits<std::streamsize>::max)())) {
                return FileFailure(
                    NgioCollisionConfigStatus::fileError,
                    path,
                    "GrassControl configuration exceeds the 1 MiB safety limit "
                    "or has an unsupported size");
            }
            std::ifstream stream(path, std::ios::binary);
            if (!stream) {
                return FileFailure(
                    NgioCollisionConfigStatus::fileError,
                    path,
                    "could not open explicit GrassControl configuration");
            }
            const auto expectedSize = static_cast<std::size_t>(fileSize);
            std::string content(expectedSize + 1u, '\0');
            stream.read(content.data(), static_cast<std::streamsize>(
                content.size()));
            const auto bytesRead = stream.gcount();
            if (stream.bad() ||
                bytesRead < 0 || static_cast<std::size_t>(bytesRead) <
                    expectedSize) {
                return FileFailure(
                    NgioCollisionConfigStatus::fileError,
                    path,
                    "explicit GrassControl configuration could not be read "
                    "completely");
            }
            if (static_cast<std::size_t>(bytesRead) > expectedSize) {
                return FileFailure(
                    NgioCollisionConfigStatus::fileError,
                    path,
                    "explicit GrassControl configuration grew while being read");
            }
            content.resize(expectedSize);
            return ResolveNgioCollisionConfig({ path.string(), content });
        }
        catch (const std::bad_alloc&) {
            NgioCollisionConfigResolution result;
            result.status = NgioCollisionConfigStatus::allocationFailure;
            result.error = "GrassControl configuration allocation failure";
            return result;
        }
    }

    NgioCollisionConfigConversionResult ConvertNgioCollisionConfig(
        const NgioCollisionConfig& config)
    {
        try {
            NgioCollisionConfigConversionResult result;
            result.settings = NgioCollisionSettings::
                WithNormalizedProviderPolicies();
            result.settings.rayCastEnabled = config.rayCastEnabled.effective;
            result.settings.cliffsEnabled = config.cliffsEnabled.effective;
            result.settings.rayCastMode = static_cast<NgioRayCastMode>(
                config.rayCastMode.effective);
            result.settings.rayDepth = config.rayDepth.effective;
            result.settings.rayHeight = config.rayHeight.effective;
            result.settings.textureWidth = config.textureWidth.effective;
            result.settings.widthOverride = config.rayCastWidth.effective >
                0.0F ? std::optional<float>(config.rayCastWidth.effective) :
                std::nullopt;
            result.settings.widthMultiplier =
                config.rayCastWidthMultiplier.effective;
            result.settings.collisionLayerMask =
                config.collisionLayerMask.effective;
            result.blockers = ConversionBlockers(config);
            if (!result.blockers.empty()) {
                result.status = NgioCollisionConfigStatus::unsupported;
                result.error = result.blockers.front();
                return result;
            }
            result.status = NgioCollisionConfigStatus::ready;
            return result;
        }
        catch (const std::bad_alloc&) {
            NgioCollisionConfigConversionResult result;
            result.status = NgioCollisionConfigStatus::allocationFailure;
            result.error = "GrassControl configuration allocation failure";
            return result;
        }
    }

    NgioBoundCollisionSettings::NgioBoundCollisionSettings(
        NgioBoundCollisionSettings&& other) noexcept
        : settings_(std::move(other.settings_)),
          ignoredBases_(std::move(other.ignoredBases_)),
          ignoredGrass_(std::move(other.ignoredGrass_)),
          ignoredTextures_(std::move(other.ignoredTextures_)),
          cliffBases_(std::move(other.cliffBases_))
    {
        Rebind();
        other.Rebind();
    }

    NgioBoundCollisionSettings& NgioBoundCollisionSettings::operator=(
        NgioBoundCollisionSettings&& other) noexcept
    {
        if (this != &other) {
            settings_ = std::move(other.settings_);
            ignoredBases_ = std::move(other.ignoredBases_);
            ignoredGrass_ = std::move(other.ignoredGrass_);
            ignoredTextures_ = std::move(other.ignoredTextures_);
            cliffBases_ = std::move(other.cliffBases_);
            Rebind();
            other.Rebind();
        }
        return *this;
    }

    void NgioBoundCollisionSettings::Rebind() const noexcept
    {
        settings_.ignoredBases = ignoredBases_;
        settings_.ignoredGrass = ignoredGrass_;
        settings_.ignoredTextures = ignoredTextures_;
        settings_.cliffBases = cliffBases_;
    }

    const NgioCollisionSettings& NgioBoundCollisionSettings::View()
        const noexcept
    {
        Rebind();
        return settings_;
    }

    const std::vector<FormKey>& NgioBoundCollisionSettings::IgnoredBases()
        const noexcept
    {
        return ignoredBases_;
    }

    const std::vector<FormKey>& NgioBoundCollisionSettings::IgnoredGrass()
        const noexcept
    {
        return ignoredGrass_;
    }

    const std::vector<FormKey>& NgioBoundCollisionSettings::IgnoredTextures()
        const noexcept
    {
        return ignoredTextures_;
    }

    const std::vector<FormKey>& NgioBoundCollisionSettings::CliffBases()
        const noexcept
    {
        return cliffBases_;
    }

    NgioCollisionConfigBindingResult BindNgioCollisionConfig(
        const NgioCollisionConfig& config,
        std::span<const PluginHeader> plugins,
        const FormIdResolver& resolver,
        const WinningRecordIndex& winningRecords)
    {
        NgioCollisionConfigBindingResult result;
        try {
            // A count-only check is insufficient: reordering, renaming, or
            // changing a style/master relationship can keep the count while
            // changing every runtime FormID interpretation. Rebuild the
            // descriptor from the supplied headers and require both the
            // resolver and winning index to carry that exact snapshot.
            const auto expectedResolver = FormIdResolver::Create(plugins);
            if (!expectedResolver ||
                expectedResolver.value.SnapshotDescriptor().empty() ||
                resolver.SnapshotDescriptor().empty() ||
                winningRecords.SnapshotDescriptor().empty() ||
                resolver.PluginCount() != plugins.size() ||
                expectedResolver.value.SnapshotDescriptor() !=
                    resolver.SnapshotDescriptor() ||
                winningRecords.SnapshotDescriptor() !=
                    resolver.SnapshotDescriptor()) {
                result.status = NgioCollisionConfigStatus::invalidInput;
                result.error =
                    "load-order-bound FormID binding received a mismatched "
                    "load-order/resolver/winning-record snapshot";
                result.blockers.push_back("load-order-snapshot-mismatch");
                return result;
            }

            // Texture forms imply a LAND sampler, which this provider does
            // not have.  Refuse before looking at candidates or attempting a
            // partial list conversion.
            if (!config.textureForms.effective.empty()) {
                result.status = NgioCollisionConfigStatus::unsupported;
                result.error = "landscape-texture-sampling-unsupported";
                result.blockers.push_back(result.error);
                result.lists.push_back({
                    NgioCollisionFormListKind::ignoredTextures,
                    "Ray-cast-texture-forms",
                    0u,
                    0u,
                    config.textureForms.effectiveProvenance.source,
                    config.textureForms.effectiveProvenance.line,
                });
                return result;
            }
            if (config.cliffsEnabled.effective &&
                config.cliffForms.effective.empty()) {
                result.status = NgioCollisionConfigStatus::unsupported;
                result.error =
                    "grass-cliffs-enabled-requires-bound-cliff-forms";
                result.blockers.push_back(result.error);
                return result;
            }

            NgioCollisionConfig conversionConfig = config;
            // The raw converter remains intentionally file-only and refuses
            // nonempty project lists.  Clear only after the texture refusal,
            // then restore the enabled/cliff state after scalar validation.
            conversionConfig.ignoredForms.effective.clear();
            conversionConfig.ignoredGrassForms.effective.clear();
            conversionConfig.textureForms.effective.clear();
            conversionConfig.cliffForms.effective.clear();
            conversionConfig.cliffsEnabled.effective = false;
            const auto converted = ConvertNgioCollisionConfig(conversionConfig);
            if (!converted) {
                result.status = converted.status;
                result.blockers = converted.blockers;
                result.error = converted.error;
                return result;
            }

            NgioBoundCollisionSettings bound;
            bound.settings_ = converted.settings;
            bound.settings_.cliffsEnabled = config.cliffsEnabled.effective;

            const auto pluginIndexFor = [&](std::string_view name)
                -> std::optional<std::size_t> {
                const auto normalized = NormalizePluginName(name);
                for (std::size_t index = 0u; index < plugins.size(); ++index) {
                    if (NormalizePluginName(plugins[index].name) == normalized) {
                        return index;
                    }
                }
                return std::nullopt;
            };
            const auto hexValue = [](std::string_view text,
                                     std::uint32_t& value) noexcept {
                if (text.empty() || text.size() > 8u) {
                    return false;
                }
                const auto parsed = std::from_chars(
                    text.data(), text.data() + text.size(), value, 16);
                return parsed.ec == std::errc{} &&
                    parsed.ptr == text.data() + text.size();
            };
            const auto listText = [](NgioCollisionFormListKind kind,
                                     const NgioCollisionConfig& source)
                -> std::string_view {
                switch (kind) {
                case NgioCollisionFormListKind::ignoredBases:
                    return source.ignoredForms.effective;
                case NgioCollisionFormListKind::ignoredGrass:
                    return source.ignoredGrassForms.effective;
                case NgioCollisionFormListKind::ignoredTextures:
                    return source.textureForms.effective;
                case NgioCollisionFormListKind::cliffBases:
                    return source.cliffForms.effective;
                }
                return {};
            };
            const auto settingName = [](NgioCollisionFormListKind kind)
                -> std::string_view {
                switch (kind) {
                case NgioCollisionFormListKind::ignoredBases:
                    return "Ray-cast-ignore-forms";
                case NgioCollisionFormListKind::ignoredGrass:
                    return "Ray-cast-ignore-grass-forms";
                case NgioCollisionFormListKind::ignoredTextures:
                    return "Ray-cast-texture-forms";
                case NgioCollisionFormListKind::cliffBases:
                    return "Grass-cliffs-forms";
                }
                return "unknown";
            };
            const auto provenanceFor = [&](NgioCollisionFormListKind kind)
                -> const NgioCollisionConfigProvenance& {
                switch (kind) {
                case NgioCollisionFormListKind::ignoredBases:
                    return config.ignoredForms.effectiveProvenance;
                case NgioCollisionFormListKind::ignoredGrass:
                    return config.ignoredGrassForms.effectiveProvenance;
                case NgioCollisionFormListKind::ignoredTextures:
                    return config.textureForms.effectiveProvenance;
                case NgioCollisionFormListKind::cliffBases:
                    return config.cliffForms.effectiveProvenance;
                }
                return config.ignoredForms.effectiveProvenance;
            };

            const auto listKinds = std::array{
                NgioCollisionFormListKind::ignoredBases,
                NgioCollisionFormListKind::ignoredGrass,
                NgioCollisionFormListKind::ignoredTextures,
                NgioCollisionFormListKind::cliffBases,
            };
            for (const auto kind : listKinds) {
                const auto text = listText(kind, config);
                const auto& provenance = provenanceFor(kind);
                NgioCollisionFormListBindingSummary summary{
                    kind,
                    std::string(settingName(kind)),
                    0u,
                    0u,
                    provenance.source,
                    provenance.line,
                };
                std::vector<FormKey>* destination = nullptr;
                switch (kind) {
                case NgioCollisionFormListKind::ignoredBases:
                    destination = &bound.ignoredBases_;
                    break;
                case NgioCollisionFormListKind::ignoredGrass:
                    destination = &bound.ignoredGrass_;
                    break;
                case NgioCollisionFormListKind::ignoredTextures:
                    destination = &bound.ignoredTextures_;
                    break;
                case NgioCollisionFormListKind::cliffBases:
                    destination = &bound.cliffBases_;
                    break;
                }

                std::size_t offset = 0u;
                std::size_t entryIndex = 0u;
                while (offset <= text.size()) {
                    const auto separator = text.find(';', offset);
                    auto entry = separator == std::string_view::npos ?
                        text.substr(offset) : text.substr(offset,
                            separator - offset);
                    entry = Trim(entry);
                    if (!entry.empty()) {
                        ++summary.inputEntries;
                        if (summary.inputEntries >
                            kMaximumNgioCollisionFormListEntries) {
                            const auto blocker =
                                "form-list-resource-limit:" + summary.setting;
                            result.status = NgioCollisionConfigStatus::unsupported;
                            result.error = blocker;
                            result.blockers.push_back(blocker);
                            return result;
                        }
                        ++entryIndex;
                        const auto colon = entry.find(':');
                        const auto hasSecondColon = colon !=
                            std::string_view::npos &&
                            entry.find(':', colon + 1u) !=
                                std::string_view::npos;
                        auto idText = colon == std::string_view::npos ?
                            std::string_view{} : Trim(entry.substr(0u, colon));
                        auto pluginText = colon == std::string_view::npos ?
                            std::string_view{} : Trim(entry.substr(colon + 1u));
                        const auto malformed = [&]() {
                            const auto blocker =
                                "form-list-malformed:" + summary.setting +
                                "[" + std::to_string(entryIndex) + "]";
                            result.status = NgioCollisionConfigStatus::unsupported;
                            result.error = blocker;
                            result.blockers.push_back(blocker);
                        };
                        if (colon == std::string_view::npos ||
                            hasSecondColon || idText.empty() ||
                            pluginText.empty()) {
                            malformed();
                            return result;
                        }
                        bool lightPrefix = false;
                        if (idText.size() >= 2u &&
                            (idText[0] == 'f' || idText[0] == 'F') &&
                            (idText[1] == 'e' || idText[1] == 'E')) {
                            lightPrefix = true;
                            idText.remove_prefix(2u);
                        }
                        std::uint32_t parsedId = 0u;
                        if (!hexValue(idText, parsedId)) {
                            malformed();
                            return result;
                        }
                        const auto pluginIndex = pluginIndexFor(pluginText);
                        if (!pluginIndex) {
                            const auto blocker =
                                "form-list-missing-plugin:" + summary.setting +
                                "[" + std::to_string(entryIndex) + "]";
                            result.status = NgioCollisionConfigStatus::unsupported;
                            result.error = blocker;
                            result.blockers.push_back(blocker);
                            return result;
                        }
                        const auto& plugin = plugins[*pluginIndex];
                        if (lightPrefix && plugin.style != PluginStyle::small) {
                            const auto blocker =
                                "form-list-unrepresentable-style:" + summary.setting +
                                "[" + std::to_string(entryIndex) + "]";
                            result.status = NgioCollisionConfigStatus::unsupported;
                            result.error = blocker;
                            result.blockers.push_back(blocker);
                            return result;
                        }
                        const auto localId = plugin.style == PluginStyle::small ?
                            parsedId & 0xFFFu : parsedId & 0xFFFFFFu;
                        const FormKey key{
                            NormalizePluginName(plugin.name), localId };
                        const auto encoded = resolver.EncodeRuntimeFormId(key);
                        if (!encoded) {
                            const auto blocker =
                                "form-list-unrepresentable-key:" + summary.setting +
                                "[" + std::to_string(entryIndex) + "]";
                            result.status = NgioCollisionConfigStatus::unsupported;
                            result.error = blocker;
                            result.blockers.push_back(blocker);
                            return result;
                        }
                        const auto lookup = winningRecords.Lookup(key);
                        if (lookup.status == WinningRecordLookupStatus::missing) {
                            const auto blocker =
                                "form-list-missing-record:" + summary.setting +
                                "[" + std::to_string(entryIndex) + "]";
                            result.status = NgioCollisionConfigStatus::unsupported;
                            result.error = blocker;
                            result.blockers.push_back(blocker);
                            return result;
                        }
                        if (lookup.status == WinningRecordLookupStatus::deleted) {
                            const auto blocker =
                                "form-list-deleted-record:" + summary.setting +
                                "[" + std::to_string(entryIndex) + "]";
                            result.status = NgioCollisionConfigStatus::unsupported;
                            result.error = blocker;
                            result.blockers.push_back(blocker);
                            return result;
                        }
                        destination->push_back(key);
                    }
                    if (separator == std::string_view::npos) {
                        break;
                    }
                    offset = separator + 1u;
                }
                std::ranges::sort(*destination, [](const FormKey& left,
                                                   const FormKey& right) {
                    return left.plugin < right.plugin ||
                        (left.plugin == right.plugin &&
                         left.localId < right.localId);
                });
                destination->erase(std::ranges::unique(*destination).begin(),
                                   destination->end());
                summary.boundEntries = destination->size();
                result.lists.push_back(std::move(summary));
            }
            bound.Rebind();
            result.value.emplace(std::move(bound));
            result.status = NgioCollisionConfigStatus::ready;
            return result;
        }
        catch (const std::bad_alloc&) {
            result.status = NgioCollisionConfigStatus::allocationFailure;
            result.error = "load-order-bound FormID binding allocation failure";
            result.blockers.push_back("form-list-allocation-failure");
            result.value.reset();
            return result;
        }
    }

    NgioCollisionRayDiagnosticValues
        NgioCollisionRayDiagnosticValuesFromSettings(
            const NgioCollisionSettings& settings) noexcept
    {
        return {
            settings.rayDepth,
            settings.rayHeight,
            settings.collisionLayerMask,
        };
    }

    std::string NgioCollisionConfigStatusText(
        NgioCollisionConfigStatus status)
    {
        switch (status) {
        case NgioCollisionConfigStatus::ready:
            return "ready";
        case NgioCollisionConfigStatus::invalidInput:
            return "invalid-input";
        case NgioCollisionConfigStatus::fileError:
            return "file-error";
        case NgioCollisionConfigStatus::unsupported:
            return "unsupported";
        case NgioCollisionConfigStatus::allocationFailure:
            return "allocation-failure";
        }
        return "unknown";
    }
}
