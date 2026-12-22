#include "ogc/settings/GrassSettings.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#if defined(__x86_64__) || defined(_M_X64)
#define OGC_SHA256_X86 1
#include <immintrin.h>
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#define OGC_SHA256_TARGET
#else
#include <cpuid.h>
#define OGC_SHA256_TARGET __attribute__((target("sha,sse4.1,ssse3")))
#endif
#endif

namespace ogc
{
    namespace
    {
        struct ParsedGrassSettings
        {
            std::optional<std::pair<std::int32_t, std::size_t>> minGrassSize;
            std::optional<std::pair<std::int32_t, std::size_t>>
                maxGrassTypesPerTexure;
            std::optional<std::pair<float, std::size_t>> texturePctThreshold;
        };

        constexpr std::array<std::uint32_t, 64> kSha256RoundConstants{
            0x428A2F98u, 0x71374491u, 0xB5C0FBCFu, 0xE9B5DBA5u,
            0x3956C25Bu, 0x59F111F1u, 0x923F82A4u, 0xAB1C5ED5u,
            0xD807AA98u, 0x12835B01u, 0x243185BEu, 0x550C7DC3u,
            0x72BE5D74u, 0x80DEB1FEu, 0x9BDC06A7u, 0xC19BF174u,
            0xE49B69C1u, 0xEFBE4786u, 0x0FC19DC6u, 0x240CA1CCu,
            0x2DE92C6Fu, 0x4A7484AAu, 0x5CB0A9DCu, 0x76F988DAu,
            0x983E5152u, 0xA831C66Du, 0xB00327C8u, 0xBF597FC7u,
            0xC6E00BF3u, 0xD5A79147u, 0x06CA6351u, 0x14292967u,
            0x27B70A85u, 0x2E1B2138u, 0x4D2C6DFCu, 0x53380D13u,
            0x650A7354u, 0x766A0ABBu, 0x81C2C92Eu, 0x92722C85u,
            0xA2BFE8A1u, 0xA81A664Bu, 0xC24B8B70u, 0xC76C51A3u,
            0xD192E819u, 0xD6990624u, 0xF40E3585u, 0x106AA070u,
            0x19A4C116u, 0x1E376C08u, 0x2748774Cu, 0x34B0BCB5u,
            0x391C0CB3u, 0x4ED8AA4Au, 0x5B9CCA4Fu, 0x682E6FF3u,
            0x748F82EEu, 0x78A5636Fu, 0x84C87814u, 0x8CC70208u,
            0x90BEFFFAu, 0xA4506CEBu, 0xBEF9A3F7u, 0xC67178F2u,
        };

        [[nodiscard]] constexpr std::uint32_t RotateRight(
            std::uint32_t value,
            unsigned amount) noexcept
        {
            return (value >> amount) | (value << (32u - amount));
        }

        void TransformSha256Block(
            const unsigned char* block,
            std::array<std::uint32_t, 8>& state) noexcept
        {
            std::array<std::uint32_t, 64> words{};
            for (std::size_t index = 0; index < 16; ++index) {
                const auto offset = index * 4;
                words[index] =
                    (static_cast<std::uint32_t>(block[offset]) << 24u) |
                    (static_cast<std::uint32_t>(block[offset + 1]) << 16u) |
                    (static_cast<std::uint32_t>(block[offset + 2]) << 8u) |
                    static_cast<std::uint32_t>(block[offset + 3]);
            }
            for (std::size_t index = 16; index < words.size(); ++index) {
                const auto previous15 = words[index - 15];
                const auto previous2 = words[index - 2];
                const auto sigma0 = RotateRight(previous15, 7) ^
                    RotateRight(previous15, 18) ^ (previous15 >> 3u);
                const auto sigma1 = RotateRight(previous2, 17) ^
                    RotateRight(previous2, 19) ^ (previous2 >> 10u);
                words[index] = words[index - 16] + sigma0 +
                    words[index - 7] + sigma1;
            }

            auto a = state[0];
            auto b = state[1];
            auto c = state[2];
            auto d = state[3];
            auto e = state[4];
            auto f = state[5];
            auto g = state[6];
            auto h = state[7];
            for (std::size_t index = 0; index < words.size(); ++index) {
                const auto sum1 = RotateRight(e, 6) ^ RotateRight(e, 11) ^
                    RotateRight(e, 25);
                const auto choose = (e & f) ^ (~e & g);
                const auto temporary1 = h + sum1 + choose +
                    kSha256RoundConstants[index] + words[index];
                const auto sum0 = RotateRight(a, 2) ^ RotateRight(a, 13) ^
                    RotateRight(a, 22);
                const auto majority = (a & b) ^ (a & c) ^ (b & c);
                const auto temporary2 = sum0 + majority;
                h = g;
                g = f;
                f = e;
                e = d + temporary1;
                d = c;
                c = b;
                b = a;
                a = temporary1 + temporary2;
            }
            state[0] += a;
            state[1] += b;
            state[2] += c;
            state[3] += d;
            state[4] += e;
            state[5] += f;
            state[6] += g;
            state[7] += h;
        }

#if defined(OGC_SHA256_X86)
        // The x86 SHA extensions (Goldmont, Zen and later): the same
        // compression function, about six times faster than the portable one.
        [[nodiscard]] bool HasSha256Instructions() noexcept
        {
#if defined(_MSC_VER) && !defined(__clang__)
            int leaf1[4]{};
            int leaf7[4]{};
            __cpuid(leaf1, 0);
            if (leaf1[0] < 7) {
                return false;
            }
            __cpuid(leaf1, 1);
            __cpuidex(leaf7, 7, 0);
            const auto ecx1 = static_cast<unsigned>(leaf1[2]);
            const auto ebx7 = static_cast<unsigned>(leaf7[1]);
#else
            unsigned eax = 0, ebx = 0, ecx = 0, edx = 0;
            if (__get_cpuid_max(0, nullptr) < 7 ||
                __get_cpuid(1, &eax, &ebx, &ecx, &edx) == 0) {
                return false;
            }
            const auto ecx1 = ecx;
            if (__get_cpuid_count(7, 0, &eax, &ebx, &ecx, &edx) == 0) {
                return false;
            }
            const auto ebx7 = ebx;
#endif
            const bool ssse3 = (ecx1 & (1u << 9u)) != 0;
            const bool sse41 = (ecx1 & (1u << 19u)) != 0;
            const bool sha = (ebx7 & (1u << 29u)) != 0;
            return ssse3 && sse41 && sha;
        }

        OGC_SHA256_TARGET void TransformSha256BlocksX86(
            const unsigned char* data,
            std::size_t blocks,
            std::array<std::uint32_t, 8>& state) noexcept
        {
            const __m128i byteSwap = _mm_set_epi64x(
                0x0C0D0E0F08090A0BLL, 0x0405060700010203LL);
            __m128i swapped = _mm_loadu_si128(
                reinterpret_cast<const __m128i*>(&state[0]));
            __m128i state1 = _mm_loadu_si128(
                reinterpret_cast<const __m128i*>(&state[4]));
            swapped = _mm_shuffle_epi32(swapped, 0xB1);      // CDAB
            state1 = _mm_shuffle_epi32(state1, 0x1B);        // EFGH
            __m128i state0 = _mm_alignr_epi8(swapped, state1, 8);  // ABEF
            state1 = _mm_blend_epi16(state1, swapped, 0xF0);       // CDGH

            for (; blocks != 0; --blocks, data += 64) {
                const __m128i abefSaved = state0;
                const __m128i cdghSaved = state1;
                __m128i words[4]{};
                // Sixteen groups of four rounds; words[g % 4] holds the
                // schedule words of group g, extended four groups ahead.
                for (std::size_t group = 0; group < 16; ++group) {
                    auto& current = words[group % 4];
                    if (group < 4) {
                        current = _mm_shuffle_epi8(
                            _mm_loadu_si128(reinterpret_cast<const __m128i*>(
                                data + group * 16)),
                            byteSwap);
                    }
                    __m128i message = _mm_add_epi32(current,
                        _mm_loadu_si128(reinterpret_cast<const __m128i*>(
                            &kSha256RoundConstants[group * 4])));
                    state1 = _mm_sha256rnds2_epu32(state1, state0, message);
                    if (group >= 3 && group <= 14) {
                        auto& next = words[(group + 1) % 4];
                        const __m128i carry = _mm_alignr_epi8(
                            current, words[(group + 3) % 4], 4);
                        next = _mm_sha256msg2_epu32(
                            _mm_add_epi32(next, carry), current);
                    }
                    message = _mm_shuffle_epi32(message, 0x0E);
                    state0 = _mm_sha256rnds2_epu32(state0, state1, message);
                    if (group >= 1 && group <= 12) {
                        auto& later = words[(group + 3) % 4];
                        later = _mm_sha256msg1_epu32(later, current);
                    }
                }
                state0 = _mm_add_epi32(state0, abefSaved);
                state1 = _mm_add_epi32(state1, cdghSaved);
            }

            swapped = _mm_shuffle_epi32(state0, 0x1B);       // FEBA
            state1 = _mm_shuffle_epi32(state1, 0xB1);        // DCHG
            state0 = _mm_blend_epi16(swapped, state1, 0xF0); // DCBA
            state1 = _mm_alignr_epi8(state1, swapped, 8);    // ABEF
            _mm_storeu_si128(reinterpret_cast<__m128i*>(&state[0]), state0);
            _mm_storeu_si128(reinterpret_cast<__m128i*>(&state[4]), state1);
        }
#endif

        void TransformSha256Blocks(
            const unsigned char* data,
            std::size_t blocks,
            std::array<std::uint32_t, 8>& state) noexcept
        {
#if defined(OGC_SHA256_X86)
            static const bool hardware =
                HasSha256Instructions() && std::getenv("OGC_SHA256_PORTABLE") == nullptr;
            if (hardware) {
                TransformSha256BlocksX86(data, blocks, state);
                return;
            }
#endif
            for (std::size_t block = 0; block < blocks; ++block) {
                TransformSha256Block(data + block * 64, state);
            }
        }

        [[nodiscard]] std::string Sha256(std::string_view input)
        {
            std::array<std::uint32_t, 8> state{
                0x6A09E667u,
                0xBB67AE85u,
                0x3C6EF372u,
                0xA54FF53Au,
                0x510E527Fu,
                0x9B05688Cu,
                0x1F83D9ABu,
                0x5BE0CD19u,
            };
            const auto* bytes = reinterpret_cast<const unsigned char*>(
                input.data());
            const auto completeBytes = input.size() - input.size() % 64;
            TransformSha256Blocks(bytes, completeBytes / 64, state);

            std::array<unsigned char, 128> tail{};
            const auto remaining = input.size() - completeBytes;
            if (remaining != 0) {
                std::copy_n(bytes + completeBytes, remaining, tail.data());
            }
            tail[remaining] = 0x80u;
            const auto tailSize = remaining < 56 ? 64u : 128u;
            const auto bitLength = static_cast<std::uint64_t>(input.size()) * 8u;
            for (std::size_t index = 0; index < 8; ++index) {
                tail[tailSize - 1 - index] = static_cast<unsigned char>(
                    bitLength >> (index * 8));
            }
            TransformSha256Blocks(tail.data(), tailSize / 64, state);

            constexpr std::string_view hex = "0123456789abcdef";
            std::string digest(64, '0');
            for (std::size_t word = 0; word < state.size(); ++word) {
                for (std::size_t byte = 0; byte < 4; ++byte) {
                    const auto value = static_cast<unsigned char>(
                        state[word] >> ((3 - byte) * 8));
                    const auto output = word * 8 + byte * 2;
                    digest[output] = hex[value >> 4u];
                    digest[output + 1] = hex[value & 0x0Fu];
                }
            }
            return digest;
        }

        [[nodiscard]] std::string_view Trim(std::string_view value) noexcept
        {
            constexpr std::string_view whitespace = " \t\r";
            const auto first = value.find_first_not_of(whitespace);
            if (first == std::string_view::npos) {
                return {};
            }
            const auto last = value.find_last_not_of(whitespace);
            return value.substr(first, last - first + 1);
        }

        template <class T>
        [[nodiscard]] bool ParseNumber(std::string_view text, T& value) noexcept
        {
            if (text.empty()) {
                return false;
            }
            const auto* first = text.data();
            const auto* last = first + text.size();
            const auto parsed = std::from_chars(first, last, value);
            return parsed.ec == std::errc{} && parsed.ptr == last;
        }

        [[nodiscard]] GrassSettingsResult<ParsedGrassSettings> ParseInput(
            const GrassSettingsTextInput& input,
            std::size_t inputIndex)
        {
            GrassSettingsResult<ParsedGrassSettings> result{};
            if (input.text.find('\0') != std::string_view::npos) {
                result.error = "settings input contains an embedded NUL byte";
                result.errorPath = input.sourcePath;
                result.errorInputIndex = inputIndex;
                return result;
            }

            std::string_view text = input.text;
            if (text.size() >= 3 &&
                static_cast<unsigned char>(text[0]) == 0xEFu &&
                static_cast<unsigned char>(text[1]) == 0xBBu &&
                static_cast<unsigned char>(text[2]) == 0xBFu) {
                text.remove_prefix(3);
            }

            bool inGrassSection = false;
            std::size_t lineNumber = 0;
            while (!text.empty()) {
                ++lineNumber;
                const auto newline = text.find('\n');
                const auto rawLine = text.substr(0, newline);
                text = newline == std::string_view::npos ?
                    std::string_view{} : text.substr(newline + 1);
                const auto line = Trim(rawLine);
                if (line.empty() || line.front() == ';' || line.front() == '#') {
                    continue;
                }
                if (line.front() == '[') {
                    if (line.size() < 2 || line.back() != ']') {
                        result.error = "malformed INI section header";
                        result.errorPath = input.sourcePath;
                        result.errorInputIndex = inputIndex;
                        result.errorLine = lineNumber;
                        return result;
                    }
                    inGrassSection =
                        Trim(line.substr(1, line.size() - 2)) ==
                        kGrassSettingsSection;
                    continue;
                }
                if (!inGrassSection) {
                    continue;
                }

                const auto separator = line.find('=');
                if (separator == std::string_view::npos) {
                    continue;
                }
                const auto key = Trim(line.substr(0, separator));
                const auto valueText = Trim(line.substr(separator + 1));
                if (key == kCorrectedMaxGrassTypesPerTextureAlias) {
                    result.error =
                        "unknown corrected key iMaxGrassTypesPerTexture; "
                        "Skyrim spells it iMaxGrassTypesPerTexure";
                    result.errorPath = input.sourcePath;
                    result.errorInputIndex = inputIndex;
                    result.errorLine = lineNumber;
                    return result;
                }

                const auto duplicate = [&]
                    (bool alreadyPresent, std::string_view settingKey) {
                    if (!alreadyPresent) {
                        return false;
                    }
                    result.error =
                        "duplicate [Grass] " + std::string(settingKey) +
                        " in one settings input";
                    result.errorPath = input.sourcePath;
                    result.errorInputIndex = inputIndex;
                    result.errorLine = lineNumber;
                    return true;
                };
                if (key == kMinGrassSizeSettingKey) {
                    if (duplicate(
                            result.value.minGrassSize.has_value(),
                            kMinGrassSizeSettingKey)) {
                        return result;
                    }
                    std::int32_t value = 0;
                    if (!ParseNumber(valueText, value)) {
                        result.error =
                            "[Grass] iMinGrassSize is not a strict int32";
                        result.errorPath = input.sourcePath;
                        result.errorInputIndex = inputIndex;
                        result.errorLine = lineNumber;
                        return result;
                    }
                    result.value.minGrassSize = { value, lineNumber };
                } else if (key == kMaxGrassTypesPerTexureSettingKey) {
                    if (duplicate(
                            result.value.maxGrassTypesPerTexure.has_value(),
                            kMaxGrassTypesPerTexureSettingKey)) {
                        return result;
                    }
                    std::int32_t value = 0;
                    if (!ParseNumber(valueText, value)) {
                        result.error =
                            "[Grass] iMaxGrassTypesPerTexure is not a strict int32";
                        result.errorPath = input.sourcePath;
                        result.errorInputIndex = inputIndex;
                        result.errorLine = lineNumber;
                        return result;
                    }
                    result.value.maxGrassTypesPerTexure = { value, lineNumber };
                } else if (key == kTexturePctThresholdSettingKey) {
                    if (duplicate(
                            result.value.texturePctThreshold.has_value(),
                            kTexturePctThresholdSettingKey)) {
                        return result;
                    }
                    float value = 0.0F;
                    if (!ParseNumber(valueText, value) || !std::isfinite(value)) {
                        result.error =
                            "[Grass] fTexturePctThreshold is not a finite float";
                        result.errorPath = input.sourcePath;
                        result.errorInputIndex = inputIndex;
                        result.errorLine = lineNumber;
                        return result;
                    }
                    result.value.texturePctThreshold = { value, lineNumber };
                }
            }
            return result;
        }

        [[nodiscard]] GrassSettingProvenance FileProvenance(
            const GrassSettingsTextInput& input,
            std::size_t inputIndex,
            std::size_t line)
        {
            return GrassSettingProvenance{
                GrassSettingSourceKind::settingsFile,
                input.sourcePath,
                inputIndex,
                line,
            };
        }

        template <class T>
        [[nodiscard]] GrassSettingProvenance OverrideProvenance(
            const TypedGrassSettingOverride<T>& override)
        {
            return GrassSettingProvenance{
                GrassSettingSourceKind::commandLine,
                override.source,
                std::nullopt,
                std::nullopt,
            };
        }

        [[nodiscard]] GrassSettingsResult<LoadedGrassSettings> FileError(
            std::string error,
            const std::filesystem::path& path,
            std::size_t inputIndex)
        {
            GrassSettingsResult<LoadedGrassSettings> result{};
            result.error = std::move(error);
            result.errorPath = path.string();
            result.errorInputIndex = inputIndex;
            return result;
        }
    }

    float NormalizeGrassSettingsTextureThreshold(float threshold) noexcept
    {
        if (std::isnan(threshold)) {
            return 0.0F;
        }
        threshold = (std::max)(threshold, 0.0F);
        return threshold > 1.0F ?
            kTexturePctThresholdAboveOneValue : threshold;
    }

    std::string ComputeSha256(std::span<const std::byte> bytes)
    {
        return Sha256(std::string_view(
            reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    }

    GrassSettingsResult<GrassSettings> ResolveGrassSettings(
        std::span<const GrassSettingsTextInput> inputs)
    {
        GrassSettingsResult<GrassSettings> result{};
        for (std::size_t inputIndex = 0;
             inputIndex < inputs.size();
             ++inputIndex) {
            const auto parsed = ParseInput(inputs[inputIndex], inputIndex);
            if (!parsed) {
                result.error = parsed.error;
                result.errorPath = parsed.errorPath;
                result.errorInputIndex = parsed.errorInputIndex;
                result.errorLine = parsed.errorLine;
                return result;
            }
            if (parsed.value.minGrassSize) {
                const auto [value, line] = *parsed.value.minGrassSize;
                result.value.minGrassSize = {
                    value,
                    value,
                    FileProvenance(inputs[inputIndex], inputIndex, line),
                };
            }
            if (parsed.value.maxGrassTypesPerTexure) {
                const auto [value, line] =
                    *parsed.value.maxGrassTypesPerTexure;
                result.value.maxGrassTypesPerTexure = {
                    value,
                    value,
                    FileProvenance(inputs[inputIndex], inputIndex, line),
                };
            }
            if (parsed.value.texturePctThreshold) {
                const auto [value, line] =
                    *parsed.value.texturePctThreshold;
                result.value.texturePctThreshold = {
                    value,
                    NormalizeGrassSettingsTextureThreshold(value),
                    FileProvenance(inputs[inputIndex], inputIndex, line),
                };
            }
        }
        return result;
    }

    GrassSettingsResult<LoadedGrassSettings> LoadExplicitGrassSettingsFiles(
        std::span<const std::filesystem::path> paths)
    {
        GrassSettingsResult<LoadedGrassSettings> result{};
        std::vector<std::string> contents;
        std::vector<GrassSettingsTextInput> inputs;
        contents.reserve(paths.size());
        inputs.reserve(paths.size());
        result.value.inputs.reserve(paths.size());
        for (std::size_t index = 0; index < paths.size(); ++index) {
            std::ifstream stream(
                paths[index],
                std::ios::binary | std::ios::ate);
            if (!stream) {
                return FileError(
                    "could not open explicit settings input",
                    paths[index],
                    index);
            }
            const auto end = stream.tellg();
            if (end < 0) {
                return FileError(
                    "could not inspect explicit settings input",
                    paths[index],
                    index);
            }
            const auto size = static_cast<std::uintmax_t>(end);
            if (size > kMaximumGrassSettingsFileSize) {
                return FileError(
                    "explicit settings input exceeds the 1 MiB safety limit",
                    paths[index],
                    index);
            }
            stream.seekg(0, std::ios::beg);
            if (!stream) {
                return FileError(
                    "could not seek explicit settings input",
                    paths[index],
                    index);
            }
            const auto expectedSize = static_cast<std::size_t>(size);
            std::string content(expectedSize + 1, '\0');
            stream.read(
                content.data(),
                static_cast<std::streamsize>(content.size()));
            const auto bytesRead = stream.gcount();
            if (stream.bad() || bytesRead < 0 ||
                static_cast<std::size_t>(bytesRead) < expectedSize) {
                return FileError(
                    "explicit settings input changed size while reading "
                    "or could not be read completely",
                    paths[index],
                    index);
            }
            if (static_cast<std::size_t>(bytesRead) > expectedSize) {
                return FileError(
                    "explicit settings input grew or contained trailing bytes "
                    "while being read",
                    paths[index],
                    index);
            }
            content.resize(expectedSize);
            result.value.inputs.push_back(GrassSettingsInputMetadata{
                paths[index].string(),
                content.size(),
                Sha256(content),
            });
            contents.push_back(std::move(content));
            inputs.push_back(GrassSettingsTextInput{
                paths[index].string(),
                contents.back(),
            });
        }
        const auto resolved = ResolveGrassSettings(inputs);
        if (!resolved) {
            result.error = resolved.error;
            result.errorPath = resolved.errorPath;
            result.errorInputIndex = resolved.errorInputIndex;
            result.errorLine = resolved.errorLine;
            return result;
        }
        result.value.settings = resolved.value;
        return result;
    }

    GrassSettingsResult<GrassSettings> ApplyGrassSettingsOverrides(
        GrassSettings settings,
        const GrassSettingsOverrides& overrides)
    {
        GrassSettingsResult<GrassSettings> result{};
        result.value = std::move(settings);
        if (overrides.minGrassSize) {
            result.value.minGrassSize = {
                overrides.minGrassSize->value,
                overrides.minGrassSize->value,
                OverrideProvenance(*overrides.minGrassSize),
            };
        }
        if (overrides.maxGrassTypesPerTexure) {
            result.value.maxGrassTypesPerTexure = {
                overrides.maxGrassTypesPerTexure->value,
                overrides.maxGrassTypesPerTexure->value,
                OverrideProvenance(*overrides.maxGrassTypesPerTexure),
            };
        }
        if (overrides.texturePctThreshold) {
            const auto value = overrides.texturePctThreshold->value;
            if (!std::isfinite(value)) {
                result.error =
                    "command-line fTexturePctThreshold is not a finite float";
                result.errorPath = overrides.texturePctThreshold->source;
                return result;
            }
            result.value.texturePctThreshold = {
                value,
                NormalizeGrassSettingsTextureThreshold(value),
                OverrideProvenance(*overrides.texturePctThreshold),
            };
        }
        return result;
    }
}
