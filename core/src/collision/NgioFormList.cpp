#include "ogc/collision/NgioFormList.h"

#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdlib>

namespace ogc
{
    namespace
    {
        // Util.h:94-110 StringHelpers::split with RemoveEmpty.
        std::vector<std::string> SplitRemoveEmpty(std::string_view text, char delimiter)
        {
            std::vector<std::string> tokens;
            std::string token;
            for (const char c : text) {
                if (c == delimiter) {
                    if (!token.empty()) tokens.push_back(token);
                    token.clear();
                } else {
                    token.push_back(c);
                }
            }
            if (!token.empty()) tokens.push_back(token);
            return tokens;
        }

        bool IsHex(char c)
        {
            return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        }
    }

    NgioFormList ParseNgioFormList(
        std::string_view text,
        const FormIdResolver& resolver,
        const std::function<bool(const FormKey&)>& formExists)
    {
        NgioFormList list;
        std::vector<std::uint32_t> forms;  // CachedFormList::Forms, by FormID
        for (const auto& entry : SplitRemoveEmpty(text, ';')) {
            const auto skip = [&](const std::string& reason) {
                list.warnings.push_back("`" + entry + "`: " + reason);
            };
            // `ix <= 0` on a size_t: only a leading ':' fails here. With no
            // ':' at all, substr(npos + 1) is the whole entry.
            const auto colon = entry.find(':');
            if (colon == 0) {
                skip("invalid input");
                continue;
            }
            std::string id = entry.substr(0, colon);
            const std::string file = colon == std::string::npos ? entry : entry.substr(colon + 1);
            bool hex = true;
            for (const char c : id) hex = hex && IsHex(c);
            if (!hex) {
                skip("invalid form ID");
                continue;
            }
            if (file.empty()) {
                skip("missing file name");
                continue;
            }
            if (id.size() >= 2) {
                const auto a = static_cast<char>(std::tolower(static_cast<unsigned char>(id[0])));
                const auto b = static_cast<char>(std::tolower(static_cast<unsigned char>(id[1])));
                if ((a == 'f' && b == 'e') || (a == '0' && b == 'x')) {
                    id.erase(0, 2);
                }
            }
            // std::stoul, base 16, 32-bit unsigned long on Windows.
            if (id.empty()) {
                skip("invalid form ID");
                continue;
            }
            unsigned long long value = 0;
            bool range = true;
            for (const char c : id) {
                value = value * 16 + static_cast<unsigned>(std::isdigit(static_cast<unsigned char>(c)) ?
                    c - '0' : std::tolower(static_cast<unsigned char>(c)) - 'a' + 10);
                if (value > 0xFFFFFFFFull) {
                    range = false;
                    break;
                }
            }
            if (!range) {
                skip("invalid form ID");
                continue;
            }
            auto local = static_cast<std::uint32_t>(value);
            // LookupLoadedModByName, then LookupLoadedLightModByName.
            const auto plugin = resolver.RuntimePlugin(file);
            if (!plugin) {
                skip("plugin not loaded");
                continue;
            }
            local &= plugin->style == PluginStyle::small ? 0xFFFu : 0xFFFFFFu;
            const FormKey key{ plugin->name, local };
            const auto runtime = resolver.EncodeRuntimeFormId(key);
            if (!runtime.error.empty() || !formExists(key)) {
                skip("no such form");
                continue;
            }
            const std::uint32_t formId = runtime.value;
            bool duplicate = false;
            for (const auto old : forms) {
                if ((old & 0x00FFFFFFu) == local) {
                    if ((formId & 0xFF000000u) > (old & 0xFF000000u)) {
                        // NGIO erases the old form from Forms while iterating
                        // it (undefined behaviour); its ID stays in Ids.
                        list.warnings.push_back("`" + entry +
                            "`: shares a local ID with an earlier entry (NGIO's handling is undefined)");
                    } else {
                        duplicate = true;
                    }
                }
            }
            if (duplicate) {
                skip("an earlier entry with this local ID wins");
                continue;
            }
            if (list.runtimeIds.insert(formId).second) {
                forms.push_back(formId);
            }
        }
        return list;
    }

    NgioCollisionLayersResult ParseNgioCollisionLayers(std::string_view text)
    {
        NgioCollisionLayersResult result;
        std::string replaced(text);
        for (auto& c : replaced) {
            if (c == ' ' || c == '\t' || c == '+') c = ',';
        }
        for (const auto& token : SplitRemoveEmpty(replaced, ',')) {
            // std::stoi: leading white space, a sign, digits; the rest ignored.
            char* end = nullptr;
            errno = 0;
            const long value = std::strtol(token.c_str(), &end, 10);
            if (end == token.c_str()) {
                result.error = "collision layer `" + token + "` is not a number";
                return result;
            }
            if (errno == ERANGE || value < INT_MIN || value > INT_MAX) {
                result.error = "collision layer `" + token + "` is out of range";
                return result;
            }
            if (value >= 0 && value < 64) {
                result.mask |= 1ull << static_cast<unsigned>(value);
            }
        }
        return result;
    }
}
