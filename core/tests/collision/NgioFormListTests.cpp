#include "ogc/collision/NgioFormList.h"

#include <array>
#include <iostream>
#include <set>
#include <stdexcept>
#include <utility>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) {
            throw std::runtime_error(message);
        }
    }

    // Skyrim.esm (00), Mod.esp (01), Light.esp (FE000).
    ogc::FormIdResolver Resolver()
    {
        const std::array headers{
            ogc::PluginHeader{ "Skyrim.esm", ogc::PluginStyle::full, {} },
            ogc::PluginHeader{ "Mod.esp", ogc::PluginStyle::full, { "Skyrim.esm" } },
            ogc::PluginHeader{ "Light.esp", ogc::PluginStyle::small, { "Skyrim.esm" } },
        };
        auto resolver = ogc::FormIdResolver::Create(headers);
        Require(resolver.error.empty(), "resolver");
        return resolver.value;
    }

    const std::set<std::pair<std::string, std::uint32_t>> kForms{
        { "skyrim.esm", 0x013303u },
        { "skyrim.esm", 0x000801u },
        { "mod.esp", 0x000801u },
        { "light.esp", 0x801u },
    };

    bool Exists(const ogc::FormKey& key)
    {
        return kForms.contains({ key.plugin, key.localId });
    }

    void ParsesNgioSyntax()
    {
        const auto resolver = Resolver();
        const auto list = ogc::ParseNgioFormList(
            "13303:Skyrim.esm;;FE000801:LIGHT.ESP;123456:Skyrim.esm;"
            " 13303:Skyrim.esm;0x13303:Skyrim.esm;13303:;:Skyrim.esm;13303:Missing.esp;"
            "AB13303:Skyrim.esm",
            resolver, Exists);
        // 13303, the light form (FE prefix stripped, 0xFFF mask), and
        // AB13303 masked to 013303 (already present).
        Require(list.runtimeIds.size() == 2, "two forms");
        Require(list.runtimeIds.contains(0x00013303u), "Skyrim form");
        Require(list.runtimeIds.contains(0xFE000801u), "light form");
        // Missing form, leading space, 0x prefix, empty file, empty id,
        // missing plugin. AB13303 is a duplicate local ID: skipped.
        Require(list.warnings.size() == 7, "warnings");
    }

    void DuplicateLocalIds()
    {
        const auto resolver = Resolver();
        // A later-loaded plugin's form with the same local ID is added too.
        const auto later = ogc::ParseNgioFormList("801:Skyrim.esm;801:Mod.esp", resolver, Exists);
        Require(later.runtimeIds.contains(0x00000801u) && later.runtimeIds.contains(0x01000801u),
            "later plugin added");
        // An earlier-loaded one after it is skipped.
        const auto earlier = ogc::ParseNgioFormList("801:Mod.esp;801:Skyrim.esm", resolver, Exists);
        Require(earlier.runtimeIds.size() == 1 && earlier.runtimeIds.contains(0x01000801u),
            "earlier plugin skipped");
    }

    void CollisionLayers()
    {
        Require(ogc::ParseNgioCollisionLayers("1 2 13 20 31").mask ==
            ((1ull << 1) | (1ull << 2) | (1ull << 13) | (1ull << 20) | (1ull << 31)), "defaults");
        Require(ogc::ParseNgioCollisionLayers("1,2+\t13  64 -1").mask ==
            ((1ull << 1) | (1ull << 2) | (1ull << 13)), "separators and range");
        Require(ogc::ParseNgioCollisionLayers("5x").mask == (1ull << 5), "stoi ignores the rest");
        Require(ogc::ParseNgioCollisionLayers("").mask == 0, "empty");
        Require(!ogc::ParseNgioCollisionLayers("1 x").error.empty(), "not a number");
    }
}

int main()
{
    try {
        ParsesNgioSyntax();
        DuplicateLocalIds();
        CollisionLayers();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "NGIO form list tests passed\n";
    return 0;
}
