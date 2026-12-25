#include "ogc/records/InstalledGame.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <tuple>

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
// After windows.h.
#include <objbase.h>
#include <shlobj.h>
#endif

namespace ogc
{
    namespace
    {
        namespace fs = std::filesystem;

        std::string Lower(std::string text)
        {
            for (char& c : text) {
                if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
            }
            return text;
        }

        std::string Trim(const std::string& text)
        {
            const auto first = text.find_first_not_of(" \t\r\n");
            if (first == std::string::npos) return {};
            return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
        }

        // An entry of the folder, by its name in any case.
        std::optional<fs::path> Child(const fs::path& folder, const std::string& name)
        {
            std::error_code error;
            const auto exact = folder / name;
            if (fs::exists(exact, error)) return exact;
            for (fs::directory_iterator at(folder, error), end; !error && at != end; at.increment(error)) {
                if (Lower(at->path().filename().string()) == Lower(name)) return at->path();
            }
            return std::nullopt;
        }

        std::optional<fs::path> Below(fs::path folder, std::initializer_list<std::string> names)
        {
            for (const auto& name : names) {
                const auto next = Child(folder, name);
                if (!next) return std::nullopt;
                folder = *next;
            }
            return folder;
        }

        bool IsUtf8(const std::string& text)
        {
            for (std::size_t i = 0; i < text.size(); ++i) {
                const auto c = static_cast<unsigned char>(text[i]);
                const int more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 :
                    c >= 0xF0 && c < 0xF5 ? 3 : -1;
                if (more < 0) return false;
                for (int k = 0; k < more; ++k) {
                    if (++i >= text.size() || (static_cast<unsigned char>(text[i]) & 0xC0) != 0x80) return false;
                }
            }
            return true;
        }

        // The lines of a file. The game and Vortex write plugins.txt in Windows'
        // Western encoding, Mod Organizer in UTF-8.
        std::vector<std::string> Lines(const fs::path& path)
        {
            std::ifstream file(path, std::ios::binary);
            if (!file) throw std::runtime_error("cannot read " + path.string());
            std::string text{ std::istreambuf_iterator<char>(file), {} };
            if (text.starts_with("\xEF\xBB\xBF")) text.erase(0, 3);
            if (!IsUtf8(text)) {
                std::string utf8;
                for (const char c : text) {
                    const auto byte = static_cast<unsigned char>(c);
                    if (byte < 0x80) {
                        utf8 += c;
                    } else {
                        utf8 += char(0xC0 | byte >> 6);
                        utf8 += char(0x80 | (byte & 0x3F));
                    }
                }
                text = std::move(utf8);
            }
            std::vector<std::string> lines;
            for (std::size_t at = 0; at < text.size();) {
                const auto end = std::min(text.find('\n', at), text.size());
                if (const auto line = Trim(text.substr(at, end - at)); !line.empty()) lines.push_back(line);
                at = end + 1;
            }
            return lines;
        }

        // Where the user's folders are: AppData/Local and Documents.
        struct UserFolders
        {
            std::optional<fs::path> local, documents;
        };

        UserFolders FindUserFolders([[maybe_unused]] const fs::path& game,
            [[maybe_unused]] const std::string& steamId)
        {
            UserFolders found;
#ifdef _WIN32
            // Documents is often moved, to OneDrive for example.
            const auto known = [](const KNOWNFOLDERID& id) -> std::optional<fs::path> {
                wchar_t* text = nullptr;
                std::optional<fs::path> path;
                if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &text))) path = fs::path(text);
                CoTaskMemFree(text);
                return path;
            };
            found.local = known(FOLDERID_LocalAppData);
            found.documents = known(FOLDERID_Documents);
#else
            // steamapps/common/GAME -> steamapps/compatdata/ID, made by Proton.
            const auto user = Below(game.parent_path().parent_path(),
                { "compatdata", steamId, "pfx", "drive_c", "users", "steamuser" });
            if (user) {
                found.local = Below(*user, { "AppData", "Local" });
                found.documents = Child(*user, "Documents");
            }
#endif
            return found;
        }

        bool IsMaster(const fs::path& plugin)
        {
            char header[12]{};
            std::ifstream(plugin, std::ios::binary).read(header, sizeof header);
            return (header[8] & 1) != 0;  // of the flags, after the type and the size
        }

        fs::path FindPluginsTxt(const InstalledGameLayout& layout, const UserFolders& user)
        {
            std::vector<fs::path> found;
            if (user.local) {
                for (const auto& name : layout.folders) {
                    if (const auto path = Below(*user.local, { name, "plugins.txt" })) found.push_back(*path);
                }
            }
            if (found.size() == 1) return found.front();
            std::string text = found.empty() ?
                "plugins.txt was not found. Start the game's launcher once, or give the file with --plugins-txt" :
                "more than one plugins.txt was found; choose with --plugins-txt:";
            for (const auto& path : found) text += "\n  " + path.string();
            throw std::runtime_error(text);
        }

        void FindInis(InstalledGame& result, const InstalledGameLayout& layout,
            const fs::path& game, const std::optional<fs::path>& folder)
        {
            for (const auto& name : layout.inis) {
                const auto path = folder ? Child(*folder, name) : std::nullopt;
                if (path) {
                    result.inis.push_back(*path);
                } else if (name == layout.inis.front()) {
                    const auto fallback = Child(game, layout.defaultIni);
                    if (!fallback) {
                        throw std::runtime_error(name + " was not found" +
                            (folder ? " in " + folder->string() : std::string{}) +
                            ". Start the game's launcher once, or give its folder with --ini-folder");
                    }
                    result.inis.push_back(*fallback);
                    result.notes.push_back(name + " was not found; using " + fallback->string());
                }
            }
        }

        void FindPlugins(InstalledGame& result, const InstalledGameLayout& layout, const fs::path& game)
        {
            std::set<std::string> seen;
            const auto add = [&](const std::string& name) {
                if (seen.insert(Lower(name)).second) result.order.push_back(name);
            };
            for (const auto& name : layout.firstPlugins) {
                if (result.File(name)) add(name);
            }
            if (!layout.contentList.empty()) {
                if (const auto list = Child(game, layout.contentList)) {
                    for (const auto& name : Lines(*list)) {
                        if (result.File(name)) add(name);
                    }
                }
            }
            const auto fixed = result.order.size();
            for (const auto& line : Lines(result.pluginsTxt)) {
                if (line.front() == '#') continue;
                if (!layout.starred) {
                    add(line);
                } else if (line.front() == '*') {
                    add(Trim(line.substr(1)));
                }
            }
            // The game passes over a listed plugin that is not there.
            std::erase_if(result.order, [&](const std::string& name) {
                if (result.File(name)) return false;
                result.notes.push_back("active plugin not in Data, left out: " + name);
                return true;
            });
            if (!layout.starred) {
                // Masters first, then by date.
                using Key = std::tuple<bool, fs::file_time_type, std::string>;
                std::vector<std::pair<Key, std::string>> dated;
                for (std::size_t i = fixed; i < result.order.size(); ++i) {
                    const auto& path = *result.File(result.order[i]);
                    dated.push_back({ { !IsMaster(path), fs::last_write_time(path), Lower(result.order[i]) },
                        result.order[i] });
                }
                std::sort(dated.begin(), dated.end());
                for (std::size_t i = 0; i < dated.size(); ++i) {
                    result.order[fixed + i] = dated[i].second;
                    if (i > 0 && std::get<0>(dated[i].first) == std::get<0>(dated[i - 1].first) &&
                        std::get<1>(dated[i].first) == std::get<1>(dated[i - 1].first)) {
                        result.notes.push_back(dated[i - 1].second + " and " + dated[i].second +
                            " have the same date, so their order is a guess; sort your load order");
                    }
                }
            }
            for (const auto& name : result.order) result.plugins.push_back(*result.File(name));
            if (result.plugins.empty()) throw std::runtime_error("no active plugins");
        }
    }

    InstalledGameLayout InstalledSkyrim()
    {
        return { { "Skyrim Special Edition", "Skyrim Special Edition GOG", "Skyrim Special Edition EPIC",
                     "Skyrim Special Edition MS" },
            "489830", { "Skyrim.ini", "SkyrimPrefs.ini", "SkyrimCustom.ini" }, "Skyrim_Default.ini",
            { "Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm", "Dragonborn.esm" },
            "Skyrim.ccc", true };
    }

    InstalledGameLayout InstalledNewVegas()
    {
        return { { "FalloutNV" }, "22380", { "Fallout.ini", "FalloutCustom.ini" }, "Fallout_default.ini",
            { "FalloutNV.esm" }, "", false };
    }

    InstalledGameLayout InstalledOblivion()
    {
        return { { "Oblivion" }, "22330", { "Oblivion.ini" }, "Oblivion_default.ini",
            { "Oblivion.esm" }, "", false };
    }

    const fs::path* InstalledGame::File(const std::string& name) const
    {
        const auto found = files.find(Lower(name));
        return found == files.end() ? nullptr : &found->second;
    }

    std::optional<std::string> InstalledGame::Setting(const std::string& section, const std::string& key) const
    {
        std::optional<std::string> value;
        for (const auto& path : inis) {
            std::string at;
            for (const auto& line : Lines(path)) {
                if (line.front() == ';' || line.front() == '#') continue;
                if (line.front() == '[') {
                    at = Lower(Trim(line.substr(1, line.find(']') - 1)));
                } else if (const auto equals = line.find('=');
                    equals != std::string::npos && at == Lower(section) &&
                    Lower(Trim(line.substr(0, equals))) == Lower(key)) {
                    value = Trim(line.substr(equals + 1));
                }
            }
        }
        return value;
    }

    std::optional<InstalledGame> TakeInstalledGame(
        const InstalledGameLayout& layout, std::vector<std::string>& arguments)
    {
        const auto take = [&](const std::string& option) -> std::optional<fs::path> {
            std::optional<fs::path> value;
            for (auto at = std::find(arguments.begin(), arguments.end(), option); at != arguments.end();
                at = std::find(arguments.begin(), arguments.end(), option)) {
                if (at + 1 == arguments.end() || (at + 1)->empty()) throw std::runtime_error(option + " needs a value");
                value = fs::absolute(*(at + 1)).lexically_normal();
                arguments.erase(at, at + 2);
            }
            return value;
        };
        auto game = take("--game");
        const auto pluginsTxt = take("--plugins-txt");
        const auto iniFolder = take("--ini-folder");
        if (!game) {
            if (pluginsTxt || iniFolder) throw std::runtime_error("--plugins-txt and --ini-folder need --game");
            return std::nullopt;
        }
        if (!game->has_filename()) game = game->parent_path();  // it ended with a slash
        InstalledGame result;
        const auto data = Child(*game, "Data");
        if (!data) throw std::runtime_error("no Data folder in " + game->string() + " (--game is the folder of the game's exe)");
        result.data = *data;
        for (const auto& entry : fs::directory_iterator(result.data)) {
            if (entry.is_regular_file()) result.files.emplace(Lower(entry.path().filename().string()), entry.path());
        }

        const auto user = FindUserFolders(*game, layout.steamId);
        result.pluginsTxt = pluginsTxt ? *pluginsTxt : FindPluginsTxt(layout, user);
        auto inis = iniFolder;
        if (!inis && user.documents) {
            // Of the same store as plugins.txt, when that is known.
            const auto store = result.pluginsTxt.parent_path().filename().string();
            inis = Below(*user.documents, { "My Games", store });
            if (!inis) inis = Below(*user.documents, { "My Games", layout.folders.front() });
        }
        FindInis(result, layout, *game, inis);
        FindPlugins(result, layout, *game);
        return result;
    }
}
