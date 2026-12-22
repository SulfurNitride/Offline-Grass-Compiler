// GrassOracle for Fallout: New Vegas 1.4.0.525. A research plugin, not a mod.
//
// It plays a script of console commands and waits (Data/NVSE/Plugins/
// GrassOracleFNV.txt), and records every grass chunk the game creates and what
// that costs. It can also replace the game's grass with positions of its own,
// to show that a cache could.
//
// The game's functions are reached through their call sites: each `call` to one
// is pointed at a hook here. Addresses and argument lists are from reading
// fnv_decomp (091be58) and are checked by the run itself, which refuses to
// record when a function has no call sites.

#include "Nvse.h"

#include <Windows.h>
#include <Psapi.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
    struct Point
    {
        float x, y, z;
    };

    // The arguments of TESTerrainLODManager::CreateGrass.
    using UpdateGrass = void(__cdecl*)(Point camera, Point direction, float angle);
    using CreateGrass = void(__cdecl*)(int cellX, int cellY, int quad, void* land,
        std::uint32_t seed, const Point* corner, void* node, Point camera,
        const std::uint32_t* parameters, const float* densities, float fade, float range,
        std::uint32_t waterDistance, int waterState, float waterHeight,
        std::uint32_t minSlope, std::uint32_t maxSlope);
    using AddGrass = void(__cdecl*)(std::uint32_t seed, int cellX, int cellY, void* node,
        const std::uint32_t* parameters, const Point* positions, const float* colors,
        std::uint32_t count);
    using RemoveChunk = void(__cdecl*)(std::uint32_t seed);
    using LandHeight = bool(__thiscall*)(void* tes, const Point* at, float* height);

    constexpr std::uintptr_t kUpdateGrass = 0x0057D0A0;
    constexpr std::uintptr_t kCreateGrass = 0x0057DE00;
    constexpr std::uintptr_t kAddGrass = 0x00B62DE0;
    constexpr std::uintptr_t kRemoveChunk = 0x00B61370;
    constexpr std::uintptr_t kLandHeight = 0x004572e0;
    void** const kTes = reinterpret_cast<void**>(0x011DEA10);
    void** const kGrassNode = reinterpret_cast<void**>(0x011CA438);
    constexpr std::uintptr_t kStartFade = 0x011CA450;  // fGrassStartFadeDistance; value at +4
    constexpr std::uintptr_t kFadeRange = 0x011CA498;  // fGrassFadeRange
    std::uint32_t lastParameters[8];
    char** const kPlayer = reinterpret_cast<char**>(0x011DEA3C);
    constexpr float kChunk = 512.0f;  // iGrassDensityEvalSize = 2

    NvseConsole* console;
    FILE* log;
    FILE* frames;
    FILE* chunks;     // one line per chunk and grass type
    FILE* positions;  // the instances of those lines, 4 floats each
    std::uint64_t positionsWritten;
    LARGE_INTEGER frequency;
    DWORD mainThread;

    struct Step
    {
        std::string verb, text;
    };
    std::string outFolder;
    std::vector<Step> steps;
    std::size_t nextStep;
    std::uint64_t frame, waitUntilFrame;
    std::int64_t waitUntilTime;
    std::string label = "start";
    bool replace;
    bool recording = true;

    struct FrameCosts
    {
        std::int64_t update, create, add;
        unsigned updates, chunks, instances, removals, otherThread;
    } costs;
    std::int64_t lastFrame;

    // Microseconds since the plugin loaded. Direct3D 9 sets the x87 unit to
    // single precision, so this stays in integers.
    std::int64_t Now()
    {
        static LARGE_INTEGER first;
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        if (first.QuadPart == 0) {
            first = now;
        }
        return (now.QuadPart - first.QuadPart) * 1000000 / frequency.QuadPart;
    }

    void Log(const char* format, ...)
    {
        va_list arguments;
        va_start(arguments, format);
        std::vfprintf(log, format, arguments);
        va_end(arguments);
        std::fputc('\n', log);
        std::fflush(log);
    }

    // What CreateGrass is working on, for AddGrass below it.
    struct
    {
        bool active;
        int quad;
        const Point* corner;
        const float* densities;
        std::uint32_t waterDistance, minSlope, maxSlope;
        int waterState;
        float waterHeight, fade, range;
        unsigned added;
    } current;

    void __cdecl OnAddGrass(std::uint32_t seed, int cellX, int cellY, void* node,
        const std::uint32_t* parameters, const Point* points, const float* colors,
        std::uint32_t count)
    {
        const auto n = count & 0xFFFF;
        const auto start = Now();
        reinterpret_cast<AddGrass>(kAddGrass)(
            seed, cellX, cellY, node, parameters, points, colors, count);
        costs.add += Now() - start;
        current.added += n;
        costs.instances += n;
        std::memcpy(lastParameters, parameters, sizeof lastParameters);
        if (!recording) {
            return;
        }
        std::fprintf(chunks, "%llu,%s,%08X,%d,%d,%d,%.0f,%.0f,%u,%llu", frame, label.c_str(),
            seed, cellX, cellY, current.quad, current.corner ? current.corner->x : 0,
            current.corner ? current.corner->y : 0, n, positionsWritten);
        for (int word = 0; word < 8; ++word) {
            std::fprintf(chunks, ",%08X", parameters[word]);
        }
        for (int cell = 0; cell < 9; ++cell) {
            std::fprintf(chunks, ",%g", current.densities ? current.densities[cell] : 0.0f);
        }
        std::fprintf(chunks, ",%u,%d,%g,%u,%u,%g,%g\n", current.waterDistance & 0xFFFF,
            current.waterState, current.waterHeight, current.minSlope & 0xFF,
            current.maxSlope & 0xFF, current.fade, current.range);
        for (std::uint32_t i = 0; i < n; ++i) {
            std::fwrite(&points[i], sizeof(Point), 1, positions);
            std::fwrite(&colors[i], sizeof(float), 1, positions);
        }
        positionsWritten += n;
    }

    // A pattern no game code makes: a square lattice, one plant every 32 units.
    void PlaceLattice(std::uint32_t seed, int cellX, int cellY, void* node,
        const std::uint32_t* parameters, const Point& corner)
    {
        std::vector<Point> points;
        std::vector<float> colors;
        for (float x = 16; x < kChunk; x += 32) {
            for (float y = 16; y < kChunk; y += 32) {
                Point at{ corner.x + x, corner.y + y, 0 };
                float height = 0;
                if (!reinterpret_cast<LandHeight>(kLandHeight)(*kTes, &at, &height)) {
                    continue;
                }
                // The fractions hold the ground normal, straight up here.
                points.push_back({ std::floor(at.x) + 0.5f, std::floor(at.y) + 0.5f,
                    std::floor(height) + 0.97f });
                colors.push_back(0.9f);
            }
        }
        if (!points.empty()) {
            OnAddGrass(seed, cellX, cellY, node, parameters, points.data(), colors.data(),
                std::uint32_t(points.size()));
        }
    }

    void __cdecl OnCreateGrass(int cellX, int cellY, int quad, void* land,
        std::uint32_t seed, const Point* corner, void* node, Point camera,
        const std::uint32_t* parameters, const float* densities, float fade, float range,
        std::uint32_t waterDistance, int waterState, float waterHeight,
        std::uint32_t minSlope, std::uint32_t maxSlope)
    {
        costs.otherThread += GetCurrentThreadId() != mainThread;
        current = { true, quad, corner, densities, waterDistance, minSlope, maxSlope,
            waterState, waterHeight, fade, range, 0 };
        const auto start = Now();
        if (replace) {
            PlaceLattice(seed, cellX, cellY, node, parameters, *corner);
        } else {
            reinterpret_cast<CreateGrass>(kCreateGrass)(cellX, cellY, quad, land, seed, corner,
                node, camera, parameters, densities, fade, range, waterDistance, waterState,
                waterHeight, minSlope, maxSlope);
        }
        costs.create += Now() - start;
        ++costs.chunks;
        current = {};
    }

    void __cdecl OnUpdateGrass(Point camera, Point direction, float angle)
    {
        const auto start = Now();
        reinterpret_cast<UpdateGrass>(kUpdateGrass)(camera, direction, angle);
        costs.update += Now() - start;
        ++costs.updates;
    }

    void __cdecl OnRemoveChunk(std::uint32_t seed)
    {
        ++costs.removals;
        reinterpret_cast<RemoveChunk>(kRemoveChunk)(seed);
    }

    // Grass on cells that are not loaded: a flat sheet at the player's height, in
    // every cell from 3 to `cells` cells away, `spacing` (a power of 2) apart.
    // Calls add up.
    void PlaceFar(int cells, int spacing)
    {
        const auto* player = reinterpret_cast<const float*>(*kPlayer + 0x30);
        if (!*kGrassNode || lastParameters[1] == 0) {
            Log("far: no grass to copy yet");
            return;
        }
        reinterpret_cast<float*>(kStartFade)[1] = 40000;
        reinterpret_cast<float*>(kFadeRange)[1] = 4096;
        const int centerX = int(std::floor(player[0] / 4096));
        const int centerY = int(std::floor(player[1] / 4096));
        const auto start = Now();
        unsigned total = 0;
        for (int x = -cells; x <= cells; ++x) {
            for (int y = -cells; y <= cells; ++y) {
                if (std::max(std::abs(x), std::abs(y)) < 3) {
                    continue;
                }
                for (int chunk = 0; chunk < 64; ++chunk) {
                    const Point corner{ (centerX + x) * 4096.0f + (chunk % 8) * kChunk,
                        (centerY + y) * 4096.0f + (chunk / 8) * kChunk, 0 };
                    std::vector<Point> points;
                    const int side = int(kChunk) / spacing;
                    for (int i = 0; i < side * side; ++i) {
                        points.push_back({ corner.x + (i % side) * spacing + 16.5f,
                            corner.y + (i / side) * spacing + 16.5f, std::floor(player[2]) - 299.03f });
                    }
                    const std::vector<float> colors(points.size(), 0.9f);
                    const auto seed = std::uint32_t(int(corner.x)) << 16 |
                        (std::uint32_t(int(corner.y)) & 0xFFFF);
                    reinterpret_cast<AddGrass>(kAddGrass)(seed, centerX + x, centerY + y,
                        *kGrassNode, lastParameters, points.data(), colors.data(),
                        std::uint32_t(points.size()));
                    total += unsigned(points.size());
                }
            }
        }
        Log("%llu far: %u plants of %s in %lld us", frame, total,
            reinterpret_cast<const char*>(lastParameters[0]), Now() - start);
    }

    // Points every `call target` in the game's code at `hook`.
    unsigned Redirect(const char* name, std::uintptr_t target, void* hook)
    {
        constexpr std::uintptr_t begin = 0x00401000, end = begin + 12440971 - 5;
        unsigned sites = 0;
        for (auto at = begin; at < end; ++at) {
            if (*reinterpret_cast<std::uint8_t*>(at) != 0xE8) {
                continue;
            }
            std::int32_t offset;
            std::memcpy(&offset, reinterpret_cast<void*>(at + 1), 4);
            if (at + 5 + offset != target) {
                continue;
            }
            offset = std::int32_t(reinterpret_cast<std::uintptr_t>(hook) - at - 5);
            DWORD old;
            VirtualProtect(reinterpret_cast<void*>(at + 1), 4, PAGE_EXECUTE_READWRITE, &old);
            std::memcpy(reinterpret_cast<void*>(at + 1), &offset, 4);
            VirtualProtect(reinterpret_cast<void*>(at + 1), 4, old, &old);
            Log("hook %s at %08X", name, unsigned(at));
            ++sites;
        }
        const auto* code = reinterpret_cast<std::uint8_t*>(target);
        Log("%s %08X: %u call sites, starts %02X %02X %02X %02X %02X", name, unsigned(target),
            sites, code[0], code[1], code[2], code[3], code[4]);
        return sites;
    }

    void RunStep(const Step& step)
    {
        if (step.verb == "cmd") {
            const auto ok = console->RunScriptLine(step.text.c_str(), nullptr);
            const auto* p = reinterpret_cast<const float*>(*kPlayer + 0x30);
            Log("%llu cmd %s -> %d; player %.0f %.0f %.0f", frame, step.text.c_str(), ok,
                p[0], p[1], p[2]);
        } else if (step.verb == "frames") {
            waitUntilFrame = frame + std::strtoull(step.text.c_str(), nullptr, 10);
        } else if (step.verb == "ms") {
            waitUntilTime = Now() + 1000 * std::atoi(step.text.c_str());
        } else if (step.verb == "label") {
            label = step.text;
            PROCESS_MEMORY_COUNTERS memory{};
            K32GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof memory);
            Log("%llu label %s, %u MB committed", frame, label.c_str(),
                unsigned(memory.PagefileUsage >> 20));
        } else if (step.verb == "replace") {
            replace = step.text == "1";
        } else if (step.verb == "far") {
            int cells = 6, spacing = 64;
            std::sscanf(step.text.c_str(), "%d %d", &cells, &spacing);
            PlaceFar(cells, spacing);
        } else if (step.verb == "dump") {
            // The game's code as it runs: decrypted, and with the mods' patches.
            FILE* file = std::fopen((outFolder + "\\text.bin").c_str(), "wb");
            std::fwrite(reinterpret_cast<void*>(0x00401000), 12440971, 1, file);
            std::fclose(file);
        } else if (step.verb == "record") {
            recording = step.text == "1";
        } else if (step.verb == "exit") {
            Log("done");
            for (auto* file : { log, frames, chunks, positions }) {
                std::fclose(file);
            }
            TerminateProcess(GetCurrentProcess(), 0);
        } else {
            Log("unknown step %s", step.verb.c_str());
        }
    }

    void OnFrame()
    {
        const auto now = Now();
        ++frame;
        if (lastFrame != 0) {
            const auto* p = *kPlayer ? reinterpret_cast<const float*>(*kPlayer + 0x30) : nullptr;
            std::fprintf(frames, "%llu,%s,%lld,%lld,%lld,%lld,%u,%u,%u,%u,%u,%.0f,%.0f\n", frame,
                label.c_str(), now - lastFrame, costs.update, costs.create, costs.add,
                costs.updates, costs.chunks, costs.instances, costs.removals, costs.otherThread,
                p ? p[0] : 0, p ? p[1] : 0);
        }
        lastFrame = now;
        costs = {};
        if (frame % 60 == 0) {
            std::fflush(frames);
            std::fflush(chunks);
            std::fflush(positions);
        }
        while (nextStep < steps.size() && frame >= waitUntilFrame && now >= waitUntilTime) {
            RunStep(steps[nextStep++]);
        }
    }

    void OnMessage(NvseMessage* message)
    {
        static bool ready;
        if (message->type == kDeferredInit) {
            mainThread = GetCurrentThreadId();
            ready = Redirect("UpdateGrass", kUpdateGrass, &OnUpdateGrass) &&
                Redirect("CreateGrass", kCreateGrass, &OnCreateGrass) &&
                Redirect("AddGrass", kAddGrass, &OnAddGrass) &&
                Redirect("RemoveChunk", kRemoveChunk, &OnRemoveChunk);
            Log("ready %d", ready);
        } else if (message->type == kMainGameLoop && ready) {
            OnFrame();
        }
    }

    // The script: "out <folder>" first, then one "<verb> <text>" per line.
    bool ReadScript()
    {
        FILE* file = std::fopen("Data\\NVSE\\Plugins\\GrassOracleFNV.txt", "r");
        if (!file) {
            return false;
        }
        char line[512];
        while (std::fgets(line, sizeof line, file)) {
            std::string text(line);
            text.erase(text.find_last_not_of("\r\n ") + 1);
            const auto space = text.find(' ');
            Step step{ text.substr(0, space),
                space == std::string::npos ? "" : text.substr(space + 1) };
            if (step.verb == "out") {
                outFolder = step.text;
            } else if (!step.verb.empty() && step.verb[0] != '#') {
                steps.push_back(step);
            }
        }
        std::fclose(file);
        const auto open = [&](const char* name) {
            return std::fopen((outFolder + "\\" + name).c_str(), "wb");
        };
        log = open("oracle.log");
        frames = open("frames.csv");
        chunks = open("chunks.csv");
        positions = open("positions.bin");
        if (!log || !frames || !chunks || !positions) {
            return false;
        }
        std::fputs("frame,label,frame_us,update_us,create_us,add_us,updates,chunks,instances,"
                   "removals,other_thread,x,y\n", frames);
        std::fputs("frame,label,seed,cell_x,cell_y,quad,x,y,count,first,p0,p1,p2,p3,p4,p5,p6,p7,"
                   "d0,d1,d2,d3,d4,d5,d6,d7,d8,water_distance,water_state,water_height,min_slope,"
                   "max_slope,fade,range\n", chunks);
        return true;
    }
}

extern "C" __declspec(dllexport) bool NVSEPlugin_Query(const NvseInterface* nvse, PluginInfo* info)
{
    info->infoVersion = 1;
    info->name = "GrassOracleFNV";
    info->version = 1;
    return !nvse->isEditor && nvse->runtimeVersion == kRuntime_1_4_0_525;
}

extern "C" __declspec(dllexport) bool NVSEPlugin_Load(const NvseInterface* nvse)
{
    QueryPerformanceFrequency(&frequency);
    if (!ReadScript()) {
        return false;
    }
    console = static_cast<NvseConsole*>(nvse->QueryInterface(kConsoleInterface));
    auto* messaging = static_cast<NvseMessaging*>(nvse->QueryInterface(kMessagingInterface));
    Log("loaded, %zu steps", steps.size());
    return console && messaging &&
        messaging->RegisterListener(nvse->GetPluginHandle(), "NVSE", OnMessage);
}
