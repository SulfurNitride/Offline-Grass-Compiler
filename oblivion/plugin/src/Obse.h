#pragma once
// The parts of xOBSE's plugin interface that this plugin uses (llde/xOBSE 99930e1,
// obse/obse/PluginAPI.h).

#include <cstdint>

struct PluginInfo
{
    std::uint32_t infoVersion;
    const char* name;
    std::uint32_t version;
};

struct ObseInterface
{
    std::uint32_t obseVersion;
    std::uint32_t runtimeVersion;
    std::uint32_t editorVersion;
    std::uint32_t isEditor;
    bool (*RegisterCommand)(void*);
    void (*SetOpcodeBase)(std::uint32_t);
    void* (*QueryInterface)(std::uint32_t);
    std::uint32_t (*GetPluginHandle)();
};

struct ObseConsole
{
    std::uint32_t version;
    bool (*RunScriptLine)(const char* line);
};

inline constexpr std::uint32_t kConsoleInterface = 0;
inline constexpr std::uint32_t kRuntime_1_2_416 = 0x010201A0;
