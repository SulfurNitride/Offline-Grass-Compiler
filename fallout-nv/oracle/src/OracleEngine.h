// What the research plugin needs besides the plugin's Engine.h.
#pragma once

#include "../../plugin/src/Engine.h"

namespace
{
    constexpr std::uintptr_t kUpdateGrass = 0x0057D0A0;
    constexpr std::uintptr_t kRemoveChunk = 0x00B61370;
    constexpr std::uintptr_t kLandHeight = 0x004572E0;
    constexpr std::size_t kCodeSize = 12440971;
    char** const kPlayer = reinterpret_cast<char**>(0x011DEA3C);
    constexpr std::size_t kFreeCamera = 0x7E8;  // in the player: where the free camera is
    constexpr std::size_t kPlayerPosition = 0x30;
    constexpr const char* kScriptFile = "Data\\NVSE\\Plugins\\GrassOracleFNV.txt";
}
