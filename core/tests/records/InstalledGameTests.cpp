#include "ogc/assets/AssetProvider.h"
#include "ogc/records/InstalledGame.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    void Write(const fs::path& path, const std::string& text)
    {
        fs::create_directories(path.parent_path());
        std::ofstream(path, std::ios::binary) << text;
    }

    // A header with only the flags that matter; `day` is the file's date.
    void Plugin(const fs::path& path, bool master, int day)
    {
        Write(path, std::string("TES4\0\0\0\0", 8) + std::string(master ? "\1\0\0\0" : "\0\0\0\0", 4));
        fs::last_write_time(path, fs::file_time_type::clock::now() - std::chrono::hours(24 * (100 - day)));
    }

    std::string Error(const ogc::InstalledGameLayout& layout, std::vector<std::string> arguments)
    {
        try {
            (void)ogc::TakeInstalledGame(layout, arguments);
        } catch (const std::runtime_error& error) {
            return error.what();
        }
        return {};
    }

    using Names = std::vector<std::string>;

    void TestSkyrim(const fs::path& root)
    {
        const auto game = root / "Skyrim";
        for (const auto* name : { "Skyrim.esm", "Update.esm", "ccA.esl", "B.esp", "a.esp", "Off.esp" }) {
            Plugin(game / "Data" / name, false, 1);
        }
        Plugin(game / "Data" / "Na\xC3\xAFve.esp", false, 1);
        Write(game / "Skyrim.ccc", "ccA.esl\r\nccMissing.esl\r\n");
        // Vortex' encoding: one byte for the i with two dots.
        Write(root / "list" / "Plugins.txt", "# by Vortex\r\n*B.esp\r\nOff.esp\r\n*A.esp\r\n*Na\xEFve.esp\r\n*Skyrim.esm\r\n");
        Write(root / "ini" / "skyrim.ini", "[Archive]\r\nsResourceArchiveList=One.bsa, Two.bsa\r\n[Grass]\r\niMinGrassSize=20\r\n");
        Write(root / "ini" / "SkyrimCustom.ini", "[grass]\r\n;iMinGrassSize=1\r\nIMINGRASSSIZE = 40 \r\n");

        std::vector<std::string> arguments{ "--threads", "2", "--game", game.string() + "/", "--plugins-txt",
            (root / "list" / "Plugins.txt").string(), "--ini-folder", (root / "ini").string(), "--improved" };
        const auto found = ogc::TakeInstalledGame(ogc::InstalledSkyrim(), arguments);
        Require(found.has_value(), "a game");
        Require(arguments == Names{ "--threads", "2", "--improved" }, "its options are taken out");
        Require(found->order == Names{ "Skyrim.esm", "Update.esm", "ccA.esl", "B.esp", "A.esp", "Na\xC3\xAFve.esp" },
            "Skyrim's load order");
        Require(found->plugins.size() == 6 && found->plugins[4].filename() == "a.esp", "the files' own names");
        Require(found->inis.size() == 2, "the INIs that exist");
        Require(found->Setting("Grass", "iMinGrassSize") == "40", "a later INI wins");
        Require(found->Setting("Archive", "sResourceArchiveList") == "One.bsa, Two.bsa", "the archive list");
        Require(!found->Setting("Archive", "iMinGrassSize"), "only of that section");

        Write(root / "list" / "gone.txt", "*Gone.esp\r\n*B.esp\r\n");
        arguments = { "--game", game.string(), "--plugins-txt", (root / "list" / "gone.txt").string(),
            "--ini-folder", (root / "ini").string() };
        const auto gone = ogc::TakeInstalledGame(ogc::InstalledSkyrim(), arguments);
        Require(gone->order == Names{ "Skyrim.esm", "Update.esm", "ccA.esl", "B.esp" } && gone->notes.size() == 1 &&
            gone->notes[0].find("Gone.esp") != std::string::npos, "a missing plugin is left out and named");
        Require(Error(ogc::InstalledSkyrim(), { "--game", game.string(), "--plugins-txt",
            (root / "list" / "Plugins.txt").string(), "--ini-folder", (root / "list").string() })
            .find("Skyrim.ini was not found") == 0, "missing INIs are named");
    }

    void TestNewVegas(const fs::path& root)
    {
        // Its folder in a Steam library, with Proton's beside it.
        const auto game = root / "steamapps" / "common" / "Fallout New Vegas";
        Plugin(game / "Data" / "FalloutNV.esm", true, 9);
        Plugin(game / "Data" / "Late.esm", true, 8);
        Plugin(game / "Data" / "Early.esp", false, 2);
        Plugin(game / "Data" / "Later.esp", false, 3);
        Plugin(game / "Data" / "Same.esp", false, 4);
        fs::last_write_time(game / "Data" / "Same.esp", fs::last_write_time(game / "Data" / "Later.esp"));
        Write(game / "Fallout_default.ini", "[Grass]\niMinGrassSize=80\n");
        const auto user = root / "steamapps" / "compatdata" / "22380" / "pfx" / "drive_c" / "users" / "steamuser";
        const auto list = user / "AppData" / "Local" / "FalloutNV" / "plugins.txt";
        Write(list, "Same.esp\nLater.esp\nEarly.esp\nLate.esm\nFalloutNV.esm\n");

        std::vector<std::string> arguments{ "--game", game.string() };
#ifdef _WIN32
        arguments.insert(arguments.end(), { "--plugins-txt", list.string(), "--ini-folder", (root / "none").string() });
#endif
        const auto found = ogc::TakeInstalledGame(ogc::InstalledNewVegas(), arguments);
        Require(found->order == Names{ "FalloutNV.esm", "Late.esm", "Early.esp", "Later.esp", "Same.esp" },
            "masters first, then by date");
        Require(found->Setting("Grass", "iMinGrassSize") == "80", "the game's own INI when there is no other");
        Require(found->notes.size() == 2, "the missing INI and the equal dates are told");
    }

    // Vortex can deploy mods as links; they were left out without a word before.
    void TestLinkedAssets(const fs::path& root)
    {
        Write(root / "staging" / "rock.nif", "rock");
        fs::create_directories(root / "linked" / "Meshes");
        std::error_code error;
        fs::create_symlink(root / "staging" / "rock.nif", root / "linked" / "Meshes" / "Rock.nif", error);
        if (error) return;  // Windows wants a right for it
        const auto loose = ogc::CreateLooseDirectoryAssetSource("linked", root / "linked");
        Require(loose && loose.source->Read("meshes/rock.nif").bytes.size() == 4, "a linked mesh is read");
    }

    void TestOther(const fs::path& root)
    {
        std::vector<std::string> arguments{ "--density", "4" };
        Require(!ogc::TakeInstalledGame(ogc::InstalledOblivion(), arguments) && arguments.size() == 2, "without --game");
        Require(Error(ogc::InstalledOblivion(), { "--plugins-txt", "x" }).find("need --game") != std::string::npos,
            "--plugins-txt alone");
        Require(Error(ogc::InstalledOblivion(), { "--game" }).find("needs a value") != std::string::npos, "no value");
        Require(Error(ogc::InstalledOblivion(), { "--game", root.string() }).find("no Data folder") == 0, "a wrong folder");
    }
}

int main()
{
    const auto root = fs::temp_directory_path() /
        ("offline-grass-installed-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    TestSkyrim(root);
    TestNewVegas(root);
    TestLinkedAssets(root);
    TestOther(root);
    fs::remove_all(root);
    std::cout << "installed game tests passed\n";
}
