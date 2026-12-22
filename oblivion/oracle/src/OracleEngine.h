// What the research plugin needs besides the plugin's Engine.h.
#pragma once

#include "../../plugin/src/Engine.h"

namespace
{
    constexpr std::uintptr_t kUpdateGrass = 0x004EBDA0;
    constexpr std::uintptr_t kRemoveChunk = 0x007C3980;
    constexpr std::uintptr_t kLandHeight = 0x00440590;
    constexpr std::size_t kCodeSize = 0x627000;
    char** const kPlayer = reinterpret_cast<char**>(0x00B333C4);
    constexpr std::size_t kPlayerPosition = 0x2C;
    constexpr const char* kScriptFile = "Data\\OBSE\\Plugins\\GrassOracleOB.txt";
}
