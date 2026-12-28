// A research plugin, not a mod: it records the grass Fallout 4 makes.
//
// The game decides whether a plant appears with a random generator seeded from
// the clock, so two runs differ. For each call of the placement function this
// writes its input, every one of those draws, and its output. An offline copy of
// the function, given the same draws, must give the same bytes.
//
// It plays a script of console commands and waits, like the recorders of the
// other games. Addresses are RVAs in Fallout4.exe 1.11.240. In 1.10.163 it only plays
// the script, for pictures and frame times, and records nothing.
#include <Windows.h>
#include <d3d11.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace
{
    constexpr std::uint32_t kPlaceCall = 0x33AC02, kPlace = 0x33C900;
    constexpr std::uint32_t kDrawCall = 0x33CC0A, kDraw = 0x165B460;
    constexpr std::uint32_t kShapeCallMake = 0x33A9CC, kShapeCallFile = 0x33BDE3, kShape = 0x33D510;
    std::uint32_t runConsoleAt = 0x1036250, playerAt = 0x32DD370;
    constexpr std::uint32_t kRunConsoleOlder = 0x125B4A0, kPlayerOlder = 0x5AA4388;  // 1.10.163
    constexpr std::uint32_t kOlder = 0x010A0A30;
    bool older;
    constexpr std::uint32_t kRandomTable = 0x339EC10, kCosineTable = 0x3448E90;
    constexpr char kScriptFile[] = "Data\\F4SE\\Plugins\\GrassOracleFO4.txt";

    // The placement function's input, on the generator's stack (0x33AB0A).
    struct Input
    {
        std::int32_t cellX, cellY;
        std::uint32_t quadrant, pad0C;
        const std::uint8_t* land;
        const float* corner;
        const std::uint8_t* parameter;  // 0x50 bytes
        const float* density;           // parameter + 0x28
        std::uint32_t words30[6];       // water, slopes and the table counter
    };
    static_assert(sizeof(Input) == 0x48);

    // One record of grass.bin; `draws` int32 and `words` uint16 follow it.
    struct Record
    {
        char magic[4];
        std::uint32_t world, land, thread;
        std::int32_t cellX, cellY;
        std::uint32_t quadrant;
        float corner[2];
        std::uint32_t words30[6];
        std::uint8_t parameter[0x50];
        std::uint32_t grass, draws, words;
    };

    using Place = std::uint32_t (*)(std::uint8_t* manager, Input* input);
    using Draw = std::int32_t (*)(std::int32_t low, std::int32_t high);
    using RunConsole = void (*)(const char* line);

    std::uint8_t* base;
    FILE* logFile;
    FILE* grassFile;
    std::mutex guard;
    std::atomic<unsigned> calls, plants;
    thread_local std::vector<std::int32_t> drawn;
    thread_local std::uint32_t fixedState;
    enum class Gate { native, fixed } gate = Gate::native;

    struct Step
    {
        std::string verb, text;
    };
    std::vector<Step> steps;
    std::size_t nextStep;
    ULONGLONG waitUntil;
    ULONGLONG quietFor;               // "settle": wait until no grass was made or read for so long
    std::atomic<ULONGLONG> lastCall;
    std::string outFolder;
    INPUT keyUp;
    ULONGLONG keyUpAt;
    WNDPROC gameProcedure;
    constexpr UINT kTick = WM_APP + 0x3A7;

    template <class T>
    T At(std::uint32_t rva)
    {
        return reinterpret_cast<T>(base + rva);
    }

    void Log(const char* format, ...)
    {
        const std::lock_guard lock(guard);
        va_list arguments;
        va_start(arguments, format);
        std::vfprintf(logFile, format, arguments);
        va_end(arguments);
        std::fputc('\n', logFile);
        std::fflush(logFile);
    }

    std::int32_t OnDraw(std::int32_t low, std::int32_t high)
    {
        std::int32_t value;
        if (gate == Gate::fixed) {
            fixedState = fixedState * 1664525u + 1013904223u;
            value = std::int32_t((fixedState >> 16) & 0x7FFF);
        } else {
            value = At<Draw>(kDraw)(low, high);
        }
        drawn.push_back(value);
        return value;
    }

    std::uint32_t FormId(const std::uint8_t* form)
    {
        std::uint32_t id = 0;
        if (form) {
            std::memcpy(&id, form + 0x14, 4);
        }
        return id;
    }

    const std::uint8_t* Pointer(const std::uint8_t* object, std::size_t offset)
    {
        const std::uint8_t* value = nullptr;
        if (object) {
            std::memcpy(&value, object + offset, 8);
        }
        return value;
    }

    std::uint32_t OnPlace(std::uint8_t* manager, Input* input)
    {
        Record record{};
        std::memcpy(record.magic, "FO4G", 4);
        record.world = FormId(Pointer(Pointer(input->land, 0x30), 0xC8));
        record.land = FormId(input->land);
        record.thread = GetCurrentThreadId();
        record.cellX = input->cellX;
        record.cellY = input->cellY;
        record.quadrant = input->quadrant;
        std::memcpy(record.corner, input->corner, sizeof record.corner);
        std::memcpy(record.words30, input->words30, sizeof record.words30);
        std::memcpy(record.parameter, input->parameter, sizeof record.parameter);
        std::memcpy(&record.grass, input->parameter + 8, 4);
        drawn.clear();
        // Anything that depends only on the place, so that runs can be compared.
        fixedState = std::uint32_t(input->cellX * 73856093) ^ std::uint32_t(input->cellY * 19349663) ^
            std::uint32_t(int(input->corner[0]) * 83492791) ^ std::uint32_t(int(input->corner[1])) ^ record.grass;

        // It returns the number of plants: the words written, divided by 16.
        const auto returned = At<Place>(kPlace)(manager, input);

        std::uint32_t stride;
        std::memcpy(&stride, base + 0x2EDD108, 4);  // the divisor at 0x33CEB1
        const std::uint16_t* output;
        std::memcpy(&output, manager + 0x78, 8);
        record.draws = std::uint32_t(drawn.size());
        record.words = returned * stride;
        {
            const std::lock_guard lock(guard);
            std::fwrite(&record, sizeof record, 1, grassFile);
            std::fwrite(drawn.data(), 4, drawn.size(), grassFile);
            std::fwrite(output, 2, record.words, grassFile);
        }
        lastCall = GetTickCount64();
        ++calls;
        plants += returned;
        return returned;
    }

    // The shape that holds all plants of one type in 12 x 12 cells.
    using Shape = std::uint8_t* (*)(void* manager, const std::uint8_t* parameter, int blockX, int blockY,
        void* key, void* name);

    std::uint8_t* fileShape;
    Shape shapeOfFile;

    template <bool fromFile>
    std::uint8_t* OnShape(void* manager, const std::uint8_t* parameter, int blockX, int blockY, void* key, void* name)
    {
        auto* shape = (fromFile ? shapeOfFile : At<Shape>(kShape))(manager, parameter, blockX, blockY, key, name);
        static std::vector<std::uint32_t> seen;
        if (fromFile) {
            fileShape = shape;
            lastCall = GetTickCount64();
        }
        std::uint32_t grass;
        std::memcpy(&grass, parameter + 8, 4);
        const std::lock_guard lock(guard);
        for (const auto known : seen) {
            if (known == grass) {
                return shape;
            }
        }
        seen.push_back(grass);
        std::fprintf(logFile, "shape %08X %s %s block %d,%d", grass, fromFile ? "file" : "made",
            *reinterpret_cast<const char* const*>(parameter), blockX, blockY);
        for (std::size_t at = 0x158; shape && at < 0x1B0; at += 4) {
            std::uint32_t value;
            std::memcpy(&value, shape + at, 4);
            std::fprintf(logFile, " %zX:%u", at, value);
        }
        std::fputc('\n', logFile);
        return shape;
    }

    // Points one `call` at a hook, through a jump near the game's code. A target of 0
    // takes the call as it is.
    bool Redirect(std::uint32_t site, std::uint32_t target, void* hook)
    {
        static std::uint8_t* stubs = [] {
            for (std::uint64_t at = reinterpret_cast<std::uint64_t>(base) - 0x10000; at > 0x10000; at -= 0x10000) {
                if (auto* page = VirtualAlloc(reinterpret_cast<void*>(at), 0x1000, MEM_COMMIT | MEM_RESERVE,
                        PAGE_EXECUTE_READWRITE)) {
                    return static_cast<std::uint8_t*>(page);
                }
            }
            return static_cast<std::uint8_t*>(nullptr);
        }();
        auto* call = base + site;
        std::int32_t offset;
        std::memcpy(&offset, call + 1, 4);
        if (!stubs || *call != 0xE8 || (target != 0 && call + 5 + offset != base + target)) {
            Log("no such call at %08X", site);
            return false;
        }
        const std::uint8_t jump[] = { 0xFF, 0x25, 0, 0, 0, 0 };
        std::memcpy(stubs, jump, sizeof jump);
        std::memcpy(stubs + sizeof jump, &hook, 8);
        const auto distance = stubs - (call + 5);
        offset = std::int32_t(distance);
        if (offset != distance) {
            Log("no room near the game for %08X", site);
            return false;
        }
        DWORD old;
        VirtualProtect(call + 1, 4, PAGE_EXECUTE_READWRITE, &old);
        std::memcpy(call + 1, &offset, 4);
        VirtualProtect(call + 1, 4, old, &old);
        FlushInstructionCache(GetCurrentProcess(), call, 5);
        stubs += 16;
        return true;
    }

    void Save(const char* name, std::uint32_t rva, std::size_t size)
    {
        if (FILE* file = std::fopen((outFolder + "\\" + name).c_str(), "wb")) {
            std::fwrite(base + rva, 1, size, file);
            std::fclose(file);
        }
    }

    // Pictures come from the game's own swap chain: a window under Wine may keep
    // showing an old frame to other programs.
    using Present = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
    Present present;
    std::mutex pictureGuard;
    std::string picture;
    std::atomic<unsigned> frames;
    unsigned framesBefore;
    std::uint64_t framesSince;

    void SavePicture(IDXGISwapChain* chain, const std::string& path)
    {
        ID3D11Texture2D *back = nullptr, *copy = nullptr;
        ID3D11Device* device = nullptr;
        ID3D11DeviceContext* context = nullptr;
        if (FAILED(chain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back)))) {
            return;
        }
        back->GetDevice(&device);
        device->GetImmediateContext(&context);
        D3D11_TEXTURE2D_DESC about;
        back->GetDesc(&about);
        about.Usage = D3D11_USAGE_STAGING;
        about.BindFlags = 0;
        about.MiscFlags = 0;
        about.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        D3D11_MAPPED_SUBRESOURCE pixels;
        if (SUCCEEDED(device->CreateTexture2D(&about, nullptr, &copy))) {
            context->CopyResource(copy, back);
            if (SUCCEEDED(context->Map(copy, 0, D3D11_MAP_READ, 0, &pixels))) {
                if (FILE* file = std::fopen(path.c_str(), "wb")) {
                    BITMAPFILEHEADER head{ 0x4D42, 54 + about.Width * about.Height * 4, 0, 0, 54 };
                    BITMAPINFOHEADER info{ 40, LONG(about.Width), -LONG(about.Height), 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
                    std::fwrite(&head, sizeof head, 1, file);
                    std::fwrite(&info, sizeof info, 1, file);
                    std::vector<std::uint32_t> row(about.Width);
                    for (UINT y = 0; y < about.Height; ++y) {
                        std::memcpy(row.data(), static_cast<std::uint8_t*>(pixels.pData) + y * pixels.RowPitch,
                            row.size() * 4);
                        for (auto& pixel : row) {
                            if (about.Format == DXGI_FORMAT_R10G10B10A2_UNORM) {
                                pixel = (pixel >> 2 & 0xFF) << 16 | (pixel >> 12 & 0xFF) << 8 | (pixel >> 22 & 0xFF);
                            } else if (about.Format != DXGI_FORMAT_B8G8R8A8_UNORM) {
                                pixel = (pixel & 0xFF) << 16 | (pixel & 0xFF00) | (pixel >> 16 & 0xFF);
                            }
                        }
                        std::fwrite(row.data(), 4, row.size(), file);
                    }
                    std::fclose(file);
                    Log("picture %s, format %d", path.c_str(), int(about.Format));
                }
                context->Unmap(copy, 0);
            }
            copy->Release();
        }
        context->Release();
        device->Release();
        back->Release();
    }

    HRESULT STDMETHODCALLTYPE OnPresent(IDXGISwapChain* chain, UINT interval, UINT flags)
    {
        ++frames;
        std::string wanted;
        {
            const std::lock_guard lock(pictureGuard);
            wanted.swap(picture);
        }
        if (!wanted.empty()) {
            SavePicture(chain, wanted);
        }
        return present(chain, interval, flags);
    }

    // All swap chains share one table of functions, so a small one gives it.
    void HookPresent(HWND window)
    {
        const auto create = reinterpret_cast<PFN_D3D11_CREATE_DEVICE_AND_SWAP_CHAIN>(
            GetProcAddress(GetModuleHandleA("d3d11.dll"), "D3D11CreateDeviceAndSwapChain"));
        HWND own = CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, 8, 8, nullptr, nullptr, nullptr, nullptr);
        DXGI_SWAP_CHAIN_DESC about{};
        about.BufferCount = 1;
        about.BufferDesc.Width = about.BufferDesc.Height = 8;
        about.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        about.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        about.OutputWindow = own ? own : window;
        about.SampleDesc.Count = 1;
        about.Windowed = TRUE;
        IDXGISwapChain* chain = nullptr;
        ID3D11Device* device = nullptr;
        ID3D11DeviceContext* context = nullptr;
        if (!create || FAILED(create(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                D3D11_SDK_VERSION, &about, &chain, &device, nullptr, &context))) {
            Log("no pictures: no swap chain");
            return;
        }
        auto** entry = *reinterpret_cast<void***>(chain) + 8;
        DWORD old;
        present = reinterpret_cast<Present>(*entry);
        VirtualProtect(entry, 8, PAGE_READWRITE, &old);
        *entry = reinterpret_cast<void*>(&OnPresent);
        VirtualProtect(entry, 8, old, &old);
        chain->Release();
        context->Release();
        device->Release();
        DestroyWindow(own);
    }

    void LogPlace(const char* what)
    {
        const auto* player = Pointer(base + playerAt, 0);
        float at[3]{};
        if (player) {
            std::memcpy(at, player + 0xD0, sizeof at);
        }
        Log("%s; player %.0f %.0f %.0f, cell %08X; %u calls, %u plants", what, at[0], at[1], at[2],
            FormId(Pointer(player, 0xB8)), calls.load(), plants.load());
    }

    // The newest object made in this game, in the player's cell.
    std::uint32_t LastMade()
    {
        std::uint32_t last = 0, count = 0;
        if (const auto* cell = Pointer(Pointer(base + playerAt, 0), 0xB8)) {
            std::memcpy(&count, cell + 0x80, 4);
            for (std::uint32_t i = 0; i < count; ++i) {
                last = (std::max)(last, FormId(Pointer(Pointer(cell, 0x70), i * 8)));
            }
        }
        return last;
    }

    void RunStep(Step step)
    {
        if (const auto at = step.text.find("$LAST"); at != std::string::npos) {
            char id[16];
            std::snprintf(id, sizeof id, "%08X", LastMade());
            step.text.replace(at, 5, id);
        }
        if (step.verb == "cmd") {
            At<RunConsole>(runConsoleAt)(step.text.c_str());
            LogPlace(("cmd " + step.text).c_str());
        } else if (step.verb == "ms") {
            waitUntil = GetTickCount64() + std::strtoull(step.text.c_str(), nullptr, 10);
        } else if (step.verb == "settle") {
            // Counts from the first grass after this step, so a load screen is waited for.
            lastCall = 0;
            quietFor = std::strtoull(step.text.c_str(), nullptr, 10);
            waitUntil = GetTickCount64() + (older ? 20000 : 60000);  // nothing tells of grass there
        } else if (step.verb == "label") {
            LogPlace("");
            // The runner looks for "<number> label <name>," to take a picture.
            Log("%llu label %s, ", GetTickCount64(), step.text.c_str());
        } else if (step.verb == "shot") {
            const std::lock_guard lock(pictureGuard);
            picture = outFolder + "\\" + step.text + ".bmp";
        } else if (step.verb == "count") {
            framesBefore = frames;
            framesSince = GetTickCount64();
        } else if (step.verb == "speed") {
            const auto shown = frames - framesBefore;
            Log("speed %s: %.2f ms a frame", step.text.c_str(), double(GetTickCount64() - framesSince) / (shown ? shown : 1));
        } else if (step.verb == "groups") {
            // The patches of the last type that came from a file.
            const auto* list = Pointer(fileShape, 0x170);
            std::uint32_t count = 0;
            if (list) {
                std::memcpy(&count, fileShape + 0x180, 4);
            }
            for (std::uint32_t i = 0; i < count; ++i) {
                float box[7];
                std::uint32_t size;
                if (const auto* group = Pointer(list, i * 8)) {
                    std::memcpy(box, group + 0x20, sizeof box);
                    std::memcpy(&size, group + 0x4C, 4);
                    Log("group %u: %.0f %.0f %.0f half %.0f %.0f %.0f, %u plants, flags %02X %02X", i, box[0], box[1],
                        box[2], box[4], box[5], box[6], size, group[0x50], group[0x51]);
                }
            }
        } else if (step.verb == "key") {
            // By scan code, such as 28 for Enter: message boxes of mods pause the game.
            INPUT press[2]{};
            for (auto& one : press) {
                one.type = INPUT_KEYBOARD;
                one.ki.wScan = WORD(std::strtoul(step.text.c_str(), nullptr, 10));
                one.ki.dwFlags = KEYEVENTF_SCANCODE;
            }
            press[1].ki.dwFlags |= KEYEVENTF_KEYUP;
            SendInput(1, press, sizeof(INPUT));
            keyUp = press[1];
            keyUpAt = GetTickCount64() + 60;  // the game looks at keys once a frame
        } else if (step.verb == "tables") {
            Save("random-table.bin", kRandomTable, 512 * 4);
            Save("cosine-table.bin", kCosineTable, 512 * 4);
        } else if (step.verb == "exit") {
            LogPlace("end");
            const std::lock_guard lock(guard);
            std::fclose(grassFile);
            std::fputs("done\n", logFile);
            std::fclose(logFile);
            TerminateProcess(GetCurrentProcess(), 0);
        } else {
            Log("unknown step %s", step.verb.c_str());
        }
    }

    // In the game's main loop, where console commands may run.
    LRESULT CALLBACK OnMessage(HWND window, UINT message, WPARAM w, LPARAM l)
    {
        if (message == kTick) {
            if (keyUpAt != 0 && GetTickCount64() >= keyUpAt) {
                SendInput(1, &keyUp, sizeof(INPUT));
                keyUpAt = 0;
            }
            const auto last = lastCall.load();
            if (quietFor != 0 && last != 0 && GetTickCount64() >= last + quietFor) {
                waitUntil = 0;
            }
            while (nextStep < steps.size() && GetTickCount64() >= waitUntil) {
                quietFor = 0;
                RunStep(steps[nextStep++]);
            }
            return 0;
        }
        return CallWindowProcA(gameProcedure, window, message, w, l);
    }

    DWORD WINAPI Watch(void*)
    {
        HWND window = nullptr;
        while (!window) {
            Sleep(500);
            EnumWindows([](HWND candidate, LPARAM result) -> BOOL {
                DWORD process = 0;
                char name[64]{};
                GetWindowThreadProcessId(candidate, &process);
                GetClassNameA(candidate, name, sizeof name);
                if (process == GetCurrentProcessId() && std::strcmp(name, "Fallout4") == 0) {
                    *reinterpret_cast<HWND*>(result) = candidate;
                    return FALSE;
                }
                return TRUE;
            }, reinterpret_cast<LPARAM>(&window));
        }
        Log("window found");
        HookPresent(window);
        gameProcedure = reinterpret_cast<WNDPROC>(GetWindowLongPtrA(window, GWLP_WNDPROC));
        SetWindowLongPtrA(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&OnMessage));
        while (true) {
            Sleep(100);
            PostMessageA(window, kTick, 0, 0);
        }
    }

    // "out <folder>" first, then one "<verb> <text>" per line.
    bool ReadScript()
    {
        FILE* file = std::fopen(kScriptFile, "r");
        if (!file) {
            return false;
        }
        char line[512];
        while (std::fgets(line, sizeof line, file)) {
            std::string text(line);
            text.erase(text.find_last_not_of("\r\n ") + 1);
            const auto space = text.find(' ');
            Step step{ text.substr(0, space), space == std::string::npos ? "" : text.substr(space + 1) };
            if (step.verb == "out") {
                outFolder = step.text;
            } else if (step.verb == "gate") {
                gate = step.text == "fixed" ? Gate::fixed : Gate::native;
            } else if (!step.verb.empty() && step.verb[0] != '#') {
                steps.push_back(step);
            }
        }
        std::fclose(file);
        logFile = std::fopen((outFolder + "\\oracle.log").c_str(), "wb");
        grassFile = std::fopen((outFolder + "\\grass.bin").c_str(), "wb");
        return logFile && grassFile;
    }
}

struct VersionData
{
    std::uint32_t dataVersion, pluginVersion;
    char name[256], author[256];
    std::uint32_t addressIndependence, structureIndependence, compatibleVersions[16];
    std::uint32_t scriptExtenderRequired, reservedNonBreaking, reservedBreaking;
    std::uint8_t reserved[512];
};

extern "C" __declspec(dllexport) constinit VersionData F4SEPlugin_Version{
    1, 1, "GrassOracleFO4", "SulfurNitride", 0, 0, { 0x010B0F00 }, 0, 0, 0, {}
};

// F4SE for 1.10.163 asks here instead.
struct PluginInfo
{
    std::uint32_t infoVersion;
    const char* name;
    std::uint32_t version;
};
extern "C" __declspec(dllexport) bool F4SEPlugin_Query(const std::uint32_t* f4se, PluginInfo* info)
{
    *info = { 1, "GrassOracleFO4", 1 };
    return f4se[1] == kOlder && f4se[3] == 0;  // the game's version, and not the editor
}

extern "C" __declspec(dllexport) bool F4SEPlugin_Load(const std::uint32_t* f4se)
{
    base = reinterpret_cast<std::uint8_t*>(GetModuleHandleA(nullptr));
    if (!ReadScript()) {
        return false;
    }
    if (f4se[1] == kOlder) {
        older = true;
        runConsoleAt = kRunConsoleOlder;
        playerAt = kPlayerOlder;
        Log("ready 1, nothing recorded");
        CloseHandle(CreateThread(nullptr, 0, &Watch, nullptr, 0, nullptr));
        return true;
    }
    // The plugin of players may have this call already: then this one goes before it.
    std::int32_t offset;
    std::memcpy(&offset, base + kShapeCallFile + 1, 4);
    shapeOfFile = reinterpret_cast<Shape>(base + kShapeCallFile + 5 + offset);
    const bool hooked = Redirect(kPlaceCall, kPlace, reinterpret_cast<void*>(&OnPlace)) &&
        Redirect(kDrawCall, kDraw, reinterpret_cast<void*>(&OnDraw)) &&
        Redirect(kShapeCallMake, kShape, reinterpret_cast<void*>(&OnShape<false>)) &&
        Redirect(kShapeCallFile, 0, reinterpret_cast<void*>(&OnShape<true>));
    Log("gate %s\nready %d", gate == Gate::fixed ? "fixed" : "native", hooked);
    if (hooked) {
        CloseHandle(CreateThread(nullptr, 0, &Watch, nullptr, 0, nullptr));
    }
    return hooked;
}
