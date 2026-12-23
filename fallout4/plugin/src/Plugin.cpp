// Shows the grass files of Data/Grass, also beyond the cells the game has loaded.
//
// The game has a reader for these files, switched off by a setting; this switches
// it on. The reader takes only the worldspace, the position and the extra data
// from a cell. So for distant grass it gets a stand-in cell, and the game's own
// function removes that grass again. Evidence: docs/research/fo4-distant-grass.md.
//
// All addresses come from byte patterns. If one is not found, nothing is changed.
#include <Windows.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <shared_mutex>
#include <string_view>
#include <vector>

namespace
{
    using Byte = std::uint8_t;
    constexpr float kCell = 4096;
    constexpr char kIni[] = ".\\Data\\F4SE\\Plugins\\GrassCacheFO4.ini";

    // The parts of a cell that the reader and the remover use.
    struct ExtraData
    {
        std::uint64_t unused00 = 0;
        void* first = nullptr;
        void* last = &first;
        void* present = nullptr;
        std::uint64_t lock = 0;
    };
    struct Cell
    {
        std::uint64_t unused00[6]{};
        std::uint32_t lockThread = 0, lockCount = 0;  // +30
        std::uint64_t unused38 = 0;
        std::uint32_t flags = 0, unused44 = 0;        // +40, bit 0: interior
        ExtraData* extra = nullptr;                   // +48
        std::int32_t* position = nullptr;             // +50
        std::uint64_t unused58[14]{};
        void* world = nullptr;                        // +C8
        std::uint64_t unusedD0[8]{};
    };
    static_assert(offsetof(Cell, lockThread) == 0x30 && offsetof(Cell, flags) == 0x40 &&
                  offsetof(Cell, position) == 0x50 && offsetof(Cell, world) == 0xC8);

    struct Position
    {
        std::int32_t x, y;
        auto operator<=>(const Position&) const = default;
    };
    struct StandIn
    {
        Cell cell;
        ExtraData extra;
        std::int32_t position[2]{};
    };
    struct Real
    {
        void* world;
        Position at;
    };

    using Read = bool (*)(Byte* manager, Cell* cell);
    using Remove = void (*)(Byte* manager, Cell* cell);
    using Clear = void (*)(Byte* manager);
    using SetFade = void (*)(float inStart, float inEnd, float outStart, float outEnd);

    Read readGrass;
    Remove removeGrass;
    Clear clearShapes;
    SetFade setFade;
    Byte **manager, **player, *allowLoad;
    const float* fadeRange;
    int cells;
    double budget;

    // F4SE's tasks run on another thread than the game's own changes to grass, and
    // loaded and distant cells share shapes. The game's calls may overlap each other,
    // as always; ours only run when there are none. Ours never wait: a call of the
    // game can hold a lock on its cell that another one needs.
    std::shared_mutex grass;
    std::mutex guard;
    std::map<const Cell*, Real> real;  // cells of the game whose grass came from a file
    std::map<Position, StandIn*> shown;
    std::set<Position> tried;
    std::vector<std::unique_ptr<StandIn>> all;
    std::vector<StandIn*> unused;
    void* shownWorld;
    Position centre{};
    bool complete;

    void Log(const char* format, ...)
    {
        static FILE* file = std::fopen("Data\\F4SE\\Plugins\\GrassCacheFO4.log", "w");
        if (file) {
            va_list arguments;
            va_start(arguments, format);
            std::vfprintf(file, format, arguments);
            va_end(arguments);
            std::fputc('\n', file);
            std::fflush(file);
        }
    }

    bool OnRead(Byte* from, Cell* cell)
    {
        const std::shared_lock use(grass);
        const bool read = readGrass(from, cell);
        if (read && (cell->flags & 1) == 0 && cell->position) {
            const std::lock_guard lock(guard);
            real[cell] = { cell->world, { cell->position[0], cell->position[1] } };
        }
        return read;
    }

    void OnRemove(Byte* from, Cell* cell)
    {
        const std::shared_lock use(grass);
        removeGrass(from, cell);
        const std::lock_guard lock(guard);
        if (real.erase(cell)) {
            complete = false;
        }
    }

    void Hide(StandIn* one)
    {
        removeGrass(*manager, &one->cell);
        unused.push_back(one);
    }

    void HideAll()
    {
        for (const auto& [at, one] : shown) {
            Hide(one);
        }
        shown.clear();
        tried.clear();
        complete = false;
    }

    // The game drops all shapes when it moves to a far place. The remover finds a
    // shape by name, so grass still there would later be taken from a new one.
    void OnClear(Byte* from)
    {
        const std::unique_lock use(grass);
        HideAll();
        clearShapes(from);
        const std::lock_guard lock(guard);
        real.clear();
    }

    bool Show(Position at)
    {
        if (unused.empty()) {
            all.push_back(std::make_unique<StandIn>());
            unused.push_back(all.back().get());
            unused.back()->cell.extra = &unused.back()->extra;
            unused.back()->cell.position = unused.back()->position;
        }
        auto* one = unused.back();
        one->cell.world = shownWorld;
        one->position[0] = at.x;
        one->position[1] = at.y;
        if (!readGrass(*manager, &one->cell)) {
            return false;
        }
        unused.pop_back();
        shown[at] = one;
        return true;
    }

    // Once a frame, when the game does not draw.
    void Update()
    {
        *allowLoad = 1;
        const auto* cell = *player ? *reinterpret_cast<Cell**>(*player + 0xB8) : nullptr;
        const std::unique_lock use(grass, std::try_to_lock);
        // The pointer is there before the manager is complete; its node comes late.
        if (cells == 0 || !use || !*manager || !*reinterpret_cast<void**>(*manager + 0x60)) {
            return;
        }
        if (!cell || (cell->flags & 1) != 0 || !cell->position || !cell->world) {
            if (!shown.empty()) {
                HideAll();
            }
            shownWorld = nullptr;
            return;
        }
        // The game sets its own distance when it starts and when settings change.
        auto& end = *reinterpret_cast<float*>(*manager + 0x58);
        if (const float wanted = float(cells) * kCell; end != wanted) {
            end = wanted;
            setFade(0, 0, wanted - (std::min)(*fadeRange, wanted), wanted);
        }

        const Position now{ cell->position[0], cell->position[1] };
        if (cell->world != shownWorld) {
            HideAll();
            shownWorld = cell->world;
        }
        if (now != centre) {
            centre = now;
            complete = false;
        }
        const auto distance = [](Position at) {
            const std::int64_t x = at.x - centre.x, y = at.y - centre.y;
            return x * x + y * y;
        };
        std::set<Position> loaded;
        {
            const std::lock_guard lock(guard);
            for (const auto& [pointer, one] : real) {
                if (one.world == shownWorld) {
                    loaded.insert(one.at);
                }
            }
        }
        const auto reach = std::int64_t(cells + 1) * (cells + 1);
        for (auto one = shown.begin(); one != shown.end();) {
            if (loaded.contains(one->first) || distance(one->first) > reach) {
                Hide(one->second);
                tried.erase(one->first);
                one = shown.erase(one);
            } else {
                ++one;
            }
        }
        if (complete) {
            return;
        }
        std::erase_if(tried, [&](Position at) { return distance(at) > reach; });
        std::vector<Position> wanted;
        for (int y = -cells - 1; y <= cells + 1; ++y) {
            for (int x = -cells - 1; x <= cells + 1; ++x) {
                const Position at{ centre.x + x, centre.y + y };
                if (distance(at) <= reach && !loaded.contains(at) && !tried.contains(at)) {
                    wanted.push_back(at);
                }
            }
        }
        std::ranges::sort(wanted, {}, [&](Position at) { return std::pair(distance(at), at); });
        LARGE_INTEGER start, tick, second;
        QueryPerformanceFrequency(&second);
        QueryPerformanceCounter(&start);
        static double slowest = 0;
        for (const auto& at : wanted) {
            LARGE_INTEGER before = start;
            QueryPerformanceCounter(&before);
            tried.insert(at);
            Show(at);
            QueryPerformanceCounter(&tick);
            slowest = (std::max)(slowest, double(tick.QuadPart - before.QuadPart) * 1000 / double(second.QuadPart));
            if (double(tick.QuadPart - start.QuadPart) * 1000 / double(second.QuadPart) >= budget) {
                return;
            }
        }
        complete = true;
        Log("%zu distant cells around %d %d, %zu loaded; slowest %.2f ms", shown.size(), centre.x, centre.y,
            loaded.size(), slowest);
        slowest = 0;
    }

    // F4SE runs a task once, in the game's queue, and then deletes it.
    std::atomic<bool> pending;
    struct Task
    {
        virtual ~Task() { pending = false; }
        virtual void Run() { Update(); }
    };
    struct TaskInterface
    {
        std::uint32_t version;
        void (*AddTask)(Task* task);
    };
    const TaskInterface* tasks;

    DWORD WINAPI Tick(void*)
    {
        while (true) {
            Sleep(8);
            if (!pending.exchange(true)) {
                tasks->AddTask(new Task);
            }
        }
    }

    // The code of the game, searched for patterns: -1 matches any byte.
    std::basic_string_view<Byte> code;

    std::vector<const Byte*> Find(std::initializer_list<int> pattern)
    {
        std::vector<const Byte*> found;
        for (std::size_t at = 0; at + pattern.size() <= code.size(); ++at) {
            if (std::equal(pattern.begin(), pattern.end(), code.data() + at,
                    [](int wanted, Byte byte) { return wanted < 0 || wanted == byte; })) {
                found.push_back(code.data() + at);
            }
        }
        return found;
    }

    // What an instruction points to: its 4-byte offset counts from its end.
    Byte* Target(const Byte* offset, int after = 4)
    {
        std::int32_t value;
        std::memcpy(&value, offset, 4);
        return const_cast<Byte*>(offset) + after + value;
    }

    bool FindAddresses()
    {
        auto* base = reinterpret_cast<Byte*>(GetModuleHandleA(nullptr));
        const auto* headers = reinterpret_cast<IMAGE_NT_HEADERS*>(
            base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
        const auto* section = IMAGE_FIRST_SECTION(headers);
        for (int i = 0; i < headers->FileHeader.NumberOfSections; ++i) {
            if (std::memcmp(section[i].Name, ".text", 6) == 0) {
                code = { base + section[i].VirtualAddress, section[i].Misc.VirtualSize };
                break;
            }
        }
        const auto load = Find({ 0x44, 0x38, 0x2D, -1, -1, -1, -1, 0x74, -1, 0x49, 0x8B, 0xD7, 0x48, 0x8B, 0xCB, 0xE8,
            -1, -1, -1, -1, 0x84, 0xC0, 0x75, -1, 0x49, 0x8B, 0xD7, 0x48, 0x8B, 0xCB, 0xE8 });
        const auto detach = Find({ 0x83, 0x78, 0x10, 0x00, 0x74, -1, 0x48, 0x8B, 0x0D, -1, -1, -1, -1, 0x48, 0x8B, 0xD7,
            0xE8 });
        const auto cap = Find({ 0xF3, 0x0F, 0x58, 0x05, -1, -1, -1, -1, 0xF3, 0x0F, 0x11, 0x41, 0x58 });
        const auto tail = Find({ 0x0F, 0x28, 0xD3, 0x0F, 0x57, 0xC9, 0xF3, 0x0F, 0x5D, 0x15, -1, -1, -1, -1, 0x0F, 0x57,
            0xC0, 0xE9 });
        const auto clear = Find({ 0x40, 0x53, 0x57, 0x41, 0x55, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x8B, 0x15, -1, -1, -1,
            -1, 0x4C, 0x8B, 0xF9, 0x65, 0x48, 0x8B, 0x04, 0x25, 0x58, 0, 0, 0, 0xB9, -1, -1, -1, -1, 0x4C, 0x8B, 0x2C, 0xD0 });
        std::map<Byte*, int> votes;
        for (const auto* at : Find({ 0x48, 0x8B, 0x05, -1, -1, -1, -1, 0x48, 0x85, 0xC0, 0x74, -1, 0x48, 0x8B, 0x88, 0xB8,
                 0, 0, 0 })) {
            ++votes[Target(at + 3)];
        }
        const auto person = std::ranges::max_element(votes, {}, [](const auto& one) { return one.second; });
        if (load.size() != 1 || detach.size() != 1 || cap.size() != 1 || tail.size() != 1 ||
            clear.size() != 1 || votes.empty() ||
            person->second < 2) {
            Log("this version of the game is not known: %zu %zu %zu %zu %zu %zu", load.size(), detach.size(), cap.size(),
                tail.size(), clear.size(), votes.size());
            return false;
        }
        manager = reinterpret_cast<Byte**>(Target(detach[0] + 9));
        clearShapes = reinterpret_cast<Clear>(const_cast<Byte*>(clear[0]));
        allowLoad = Target(load[0] + 3);
        readGrass = reinterpret_cast<Read>(Target(load[0] + 31));
        removeGrass = reinterpret_cast<Remove>(Target(detach[0] + 17));
        fadeRange = reinterpret_cast<const float*>(Target(cap[0] + 4));
        setFade = reinterpret_cast<SetFade>(Target(tail[0] + 18));
        player = reinterpret_cast<Byte**>(person->first);
        return true;
    }

    // Leads every direct call of `function` to `hook`, by a jump near the game.
    int Redirect(const void* function, const void* hook)
    {
        static Byte* stubs = nullptr;
        for (std::uintptr_t at = reinterpret_cast<std::uintptr_t>(code.data()) & ~0xFFFFull; !stubs;) {
            at -= 0x10000;
            if (reinterpret_cast<std::uintptr_t>(code.data()) - at > 0x60000000) {
                return 0;
            }
            stubs = static_cast<Byte*>(VirtualAlloc(reinterpret_cast<void*>(at), 0x1000, MEM_COMMIT | MEM_RESERVE,
                PAGE_EXECUTE_READWRITE));
        }
        const Byte jump[] = { 0xFF, 0x25, 0, 0, 0, 0 };
        std::memcpy(stubs, jump, sizeof jump);
        std::memcpy(stubs + sizeof jump, &hook, 8);
        int count = 0;
        for (std::size_t i = 0; i + 5 <= code.size(); ++i) {
            const auto* at = code.data() + i;
            if (*at == 0xE8 && Target(at + 1) == function) {
                const auto offset = std::int32_t(stubs - (at + 5));
                DWORD old;
                VirtualProtect(const_cast<Byte*>(at + 1), 4, PAGE_EXECUTE_READWRITE, &old);
                std::memcpy(const_cast<Byte*>(at + 1), &offset, 4);
                VirtualProtect(const_cast<Byte*>(at + 1), 4, old, &old);
                ++count;
            }
        }
        stubs += 16;
        return count;
    }
}

struct F4SEInterface
{
    std::uint32_t f4se, runtime, editor, isEditor;
    void* (*QueryInterface)(std::uint32_t id);
};
struct PluginInfo
{
    std::uint32_t infoVersion;
    const char* name;
    std::uint32_t version;
};
struct VersionData
{
    std::uint32_t dataVersion, pluginVersion;
    char name[256], author[256];
    std::uint32_t addressIndependence, structureIndependence, compatibleVersions[16];
    std::uint32_t scriptExtenderRequired, reservedNonBreaking, reservedBreaking;
    std::uint8_t reserved[512];
};

// Patterns, and the structure layouts of 1.10.980+ and 1.11.137+.
extern "C" __declspec(dllexport) constinit VersionData F4SEPlugin_Version{
    1, 1, "GrassCacheFO4", "SulfurNitride", 1, 2 | 4, {}, 0, 0, 0, {}
};

// F4SE for 1.10.163 asks here instead.
extern "C" __declspec(dllexport) bool F4SEPlugin_Query(const F4SEInterface* f4se, PluginInfo* info)
{
    *info = { 1, "GrassCacheFO4", 1 };
    return f4se->isEditor == 0;
}

extern "C" __declspec(dllexport) bool F4SEPlugin_Load(const F4SEInterface* f4se)
{
    Log("game %08X, F4SE %08X", f4se->runtime, f4se->f4se);
    cells = std::clamp(int(GetPrivateProfileIntA("Grass", "Cells", 12, kIni)), 0, 40);
    budget = GetPrivateProfileIntA("Grass", "LoadMilliseconds", 2, kIni);
    tasks = static_cast<const TaskInterface*>(f4se->QueryInterface(5));
    if (!tasks || !FindAddresses()) {
        return false;
    }
    const int reads = Redirect(reinterpret_cast<const void*>(readGrass), reinterpret_cast<const void*>(&OnRead));
    const int removes = Redirect(reinterpret_cast<const void*>(removeGrass), reinterpret_cast<const void*>(&OnRemove));
    const int clears = Redirect(reinterpret_cast<const void*>(clearShapes), reinterpret_cast<const void*>(&OnClear));
    Log("%d cells; calls: %d read, %d remove, %d clear", cells, reads, removes, clears);
    CloseHandle(CreateThread(nullptr, 0, &Tick, nullptr, 0, nullptr));
    return true;
}
