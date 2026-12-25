// What an installed game loads: its plugins in load order, archives and
// settings, read from the game's folder as the game itself finds them. For the
// command line and for mod managers that put mods into Data (Vortex).
#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ogc
{
    struct InstalledGameLayout
    {
        // The names its folder below AppData/Local and below My Games can have,
        // by store; the usual one first.
        std::vector<std::string> folders;
        std::string steamId;                // for Proton's folders on Linux
        std::vector<std::string> inis;      // a later one wins
        std::string defaultIni;             // in the game's folder, read when the first is missing
        std::vector<std::string> firstPlugins;  // loaded in any case, first
        std::string contentList;            // Skyrim.ccc: loaded in any case, after them
        // plugins.txt marks active plugins with * and gives their order. Else it
        // lists the active ones, and the files' dates give the order.
        bool starred{};
    };

    [[nodiscard]] InstalledGameLayout InstalledSkyrim();
    [[nodiscard]] InstalledGameLayout InstalledNewVegas();
    [[nodiscard]] InstalledGameLayout InstalledOblivion();

    struct InstalledGame
    {
        std::filesystem::path data;
        std::filesystem::path pluginsTxt;
        std::vector<std::string> order;               // plugin names, in load order
        std::vector<std::filesystem::path> plugins;   // the same, as files
        std::vector<std::filesystem::path> inis;      // those that exist, a later one wins
        std::map<std::string, std::filesystem::path> files;  // directly in Data, by lower-case name
        std::vector<std::string> notes;               // what the user should know

        // Null when Data has no such file, in any case.
        [[nodiscard]] const std::filesystem::path* File(const std::string& name) const;
        // The value the last INI gives, trimmed.
        [[nodiscard]] std::optional<std::string> Setting(
            const std::string& section, const std::string& key) const;
    };

    // Takes `--game FOLDER`, `--plugins-txt FILE` and `--ini-folder FOLDER` out of
    // the arguments; nothing without --game. Throws std::runtime_error with a text
    // for people when something is missing.
    [[nodiscard]] std::optional<InstalledGame> TakeInstalledGame(
        const InstalledGameLayout& layout, std::vector<std::string>& arguments);
}
