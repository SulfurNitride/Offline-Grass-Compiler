#pragma once
// The parts of xNVSE's plugin interface that this plugin uses.

#include <cstdint>

struct PluginInfo
{
    std::uint32_t infoVersion;
    const char* name;
    std::uint32_t version;
};

struct NvseInterface
{
    std::uint32_t nvseVersion;
    std::uint32_t runtimeVersion;
    std::uint32_t editorVersion;
    std::uint32_t isEditor;
    bool (*RegisterCommand)(void*);
    void (*SetOpcodeBase)(std::uint32_t);
    void* (*QueryInterface)(std::uint32_t);
    std::uint32_t (*GetPluginHandle)();
};

struct NvseConsole
{
    std::uint32_t version;
    bool (*RunScriptLine)(const char* line, void* reference);
};

struct NvseMessage
{
    const char* sender;
    std::uint32_t type;
    std::uint32_t dataLen;
    void* data;
};

struct NvseMessaging
{
    std::uint32_t version;
    bool (*RegisterListener)(std::uint32_t handle, const char* sender, void (*)(NvseMessage*));
};

inline constexpr std::uint32_t kConsoleInterface = 1;
inline constexpr std::uint32_t kMessagingInterface = 2;
inline constexpr std::uint32_t kDeferredInit = 18;
inline constexpr std::uint32_t kMainGameLoop = 20;
inline constexpr std::uint32_t kRuntime_1_4_0_525 = 0x040020D0;
