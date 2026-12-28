// Shows the grass files of Data/Grass, also beyond the cells the game has loaded.
//
// The game has a reader for these files, switched off by a setting; this switches
// it on. The reader takes only the worldspace, the position and the extra data
// from a cell. So for distant grass it gets a stand-in cell, and the game's own
// function removes that grass again. Evidence: docs/research/fo4-distant-grass.md.
//
// Grass in what players build is hidden while it is read; a cell is read again when
// something in it changed. Evidence: docs/research/fo4-settlements.md.
//
// All addresses come from byte patterns. If one is not found, nothing is changed.
#include "Settlement.h"

#include <Windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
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
        bool grass;  // else the game frees the cell without calling the remover
    };
    using Items = std::vector<settlement::Item>;

    using Read = bool (*)(Byte* manager, Cell* cell);
    using Remove = void (*)(Byte* manager, Cell* cell);
    using ReadBytes = void (*)(void* stream, void* to, std::uint32_t size);
    using MakeShape = void* (*)(void* manager, const Byte* type, int blockX, int blockY, void* key, void* name);
    using Clear = void (*)(Byte* manager);
    using SetFade = void (*)(float inStart, float inEnd, float outStart, float outEnd);

    Read readGrass;
    Remove removeGrass;
    Clear clearShapes;
    ReadBytes readBytes;
    MakeShape makeShape;
    const Byte *plantsCall, *shapeCall;  // the calls of these two in the reader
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
    settlement::Shapes shapes;
    std::map<std::pair<void*, Position>, Items> built;  // by cell, also of cells left behind
    std::map<const Cell*, Items> seen;                  // at the last look
    std::set<const Cell*> changed;                      // cells to read again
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

    // What this thread is reading: the built items near the cell, the corner the
    // plants' positions count from, and the type of grass.
    struct Reading
    {
        std::vector<settlement::Placed> items;
        float corner[2]{};
        settlement::Plant plant;
        std::size_t hidden = 0;
    };
    thread_local Reading* reading;

    float FromHalf(std::uint16_t half)
    {
        const int exponent = half >> 10 & 31, fraction = half & 1023;
        const float value = exponent == 0 ? std::ldexp(float(fraction), -24) : std::ldexp(float(fraction + 1024), exponent - 25);
        return half & 0x8000 ? -value : value;
    }

    // One patch: 16 half floats for each plant. The first three are its position, the
    // fifth to thirteenth its rotation. Without that it has no size.
    void OnReadBytes(void* stream, void* to, std::uint32_t size)
    {
        readBytes(stream, to, size);
        if (!reading || reading->items.empty()) {
            return;
        }
        auto* words = static_cast<std::uint16_t*>(to);
        for (std::uint32_t i = 0; i + 16 <= size / 2; i += 16) {
            const std::array foot{ reading->corner[0] + FromHalf(words[i]), reading->corner[1] + FromHalf(words[i + 1]),
                FromHalf(words[i + 2]) };
            for (const auto& item : reading->items) {
                if (item.Hides(foot, reading->plant)) {
                    std::memset(words + i + 4, 0, 18);
                    ++reading->hidden;
                    break;
                }
            }
        }
    }

    void* OnShape(void* from, const Byte* type, int blockX, int blockY, void* key, void* name)
    {
        if (reading) {
            std::uint32_t id;
            std::memcpy(&id, type + 8, 4);
            const auto plant = shapes.plants.find(id);
            reading->plant = plant == shapes.plants.end() ? settlement::Plant{ 32, 16 } : plant->second;
        }
        return makeShape(from, type, blockX, blockY, key, name);
    }

    // Whether the item can touch grass of the cell; plants lean over its border.
    bool Near(const settlement::Item& item, Position at)
    {
        const float reach = item.shape->reach * item.scale + 256;
        const float x = item.position[0] - (float(at.x) + 0.5f) * kCell, y = item.position[1] - (float(at.y) + 0.5f) * kCell;
        return std::fabs(x) < kCell / 2 + reach && std::fabs(y) < kCell / 2 + reach;
    }

    bool ReadCell(Byte* from, Cell* cell, std::size_t* hidden = nullptr)
    {
        Reading now;
        if (!shapes.items.empty() && cell->position) {
            const Position at{ cell->position[0], cell->position[1] };
            const std::lock_guard lock(guard);
            for (int y = at.y - 2; y <= at.y + 2; ++y) {
                for (int x = at.x - 2; x <= at.x + 2; ++x) {
                    const auto items = built.find({ cell->world, { x, y } });
                    if (items == built.end()) {
                        continue;
                    }
                    for (const auto& item : items->second) {
                        if (Near(item, at)) {
                            now.items.emplace_back(item);
                        }
                    }
                }
            }
            now.corner[0] = float(at.x / 12 * 12) * kCell;  // toward 0, as the game does
            now.corner[1] = float(at.y / 12 * 12) * kCell;
        }
        reading = &now;
        const bool read = readGrass(from, cell);
        reading = nullptr;
        if (hidden) {
            *hidden = now.hidden;
        }
        return read;
    }

    bool HasGrass(const Cell* cell)
    {
        for (auto* one = static_cast<const Byte*>(cell->extra->first); one;) {
            if (one[0x12] == 0xA7) {
                return *reinterpret_cast<const std::uint32_t*>(one + 0x28) != 0;
            }
            one = *reinterpret_cast<const Byte* const*>(one + 8);
        }
        return false;
    }

    bool OnRead(Byte* from, Cell* cell)
    {
        const std::shared_lock use(grass);
        const bool read = ReadCell(from, cell);
        if (read && (cell->flags & 1) == 0 && cell->position) {
            const std::lock_guard lock(guard);
            real[cell] = { cell->world, { cell->position[0], cell->position[1] }, HasGrass(cell) };
        }
        return read;
    }

    template <class T>
    T At(const void* from, std::size_t offset)
    {
        T value;
        std::memcpy(&value, static_cast<const Byte*>(from) + offset, sizeof value);
        return value;
    }

    // The items the player made that are in this cell now: FormIDs FF......
    std::optional<Items> Look(Cell* cell)
    {
        // The lock of the cell's list: a thread and a count (0x4DBF90).
        auto* owner = reinterpret_cast<volatile LONG*>(reinterpret_cast<Byte*>(cell) + 0xC0);
        auto* count = reinterpret_cast<volatile LONG*>(reinterpret_cast<Byte*>(cell) + 0xC4);
        if (InterlockedCompareExchange(count, 1, 0) != 0) {
            return std::nullopt;
        }
        InterlockedExchange(owner, LONG(GetCurrentThreadId()));
        Items items;
        const auto* list = At<const Byte* const*>(cell, 0x70);
        const auto size = At<std::uint32_t>(cell, 0x80);
        for (std::uint32_t i = 0; list && i < size; ++i) {
            const auto* object = list[i];
            constexpr std::uint32_t deletedOrDisabled = 0x20 | 0x800;
            if (!object || At<std::uint32_t>(object, 0x14) >> 24 != 0xFF ||
                (At<std::uint32_t>(object, 0x10) & deletedOrDisabled) != 0) {
                continue;
            }
            const auto* kind = At<const Byte*>(object, 0xE0);
            const auto shape = kind ? shapes.items.find(At<std::uint32_t>(kind, 0x14)) : shapes.items.end();
            if (shape != shapes.items.end()) {
                items.push_back({ At<std::uint32_t>(object, 0x14), &shape->second, At<std::array<float, 3>>(object, 0xD0),
                    At<std::array<float, 3>>(object, 0xC0), float(At<std::uint16_t>(object, 0x108)) / 100 });
            }
        }
        InterlockedExchange(owner, 0);
        InterlockedExchange(count, 0);
        std::ranges::sort(items, {}, &settlement::Item::id);
        return items;
    }

    // Looks at one loaded cell, and reads one changed cell again. An item must rest
    // for two looks: grass does not follow what the player still moves.
    void UpdateBuilt()
    {
        if (shapes.items.empty()) {
            return;
        }
        std::map<const Cell*, Real> loaded;
        {
            const std::lock_guard lock(guard);
            loaded = real;
        }
        std::erase_if(loaded, [](const auto& one) { return !one.second.grass; });
        std::erase_if(seen, [&](const auto& one) { return !loaded.contains(one.first); });
        std::erase_if(changed, [&](const Cell* one) { return !loaded.contains(one); });
        if (loaded.empty()) {
            return;
        }
        static const Cell* last = nullptr;
        auto next = loaded.upper_bound(last);
        if (next == loaded.end()) {
            next = loaded.begin();
        }
        last = next->first;
        if (auto items = Look(const_cast<Cell*>(last))) {
            const auto before = seen.find(last);
            const bool rests = before != seen.end() && before->second == *items;
            const std::pair place(next->second.world, next->second.at);
            Items old;
            {
                const std::lock_guard lock(guard);
                if (const auto known = built.find(place); known != built.end()) {
                    old = known->second;
                }
                if (rests && old != *items) {
                    built[place] = *items;
                }
            }
            if (rests && old != *items) {
                std::size_t count = 0;
                const auto mark = [&](const Items& some, const Items& others) {
                    for (const auto& item : some) {
                        if (std::ranges::find(others, item) != others.end()) {
                            continue;
                        }
                        ++count;
                        for (const auto& [cell, one] : loaded) {
                            if (one.world == next->second.world && Near(item, one.at)) {
                                changed.insert(cell);
                            }
                        }
                    }
                };
                mark(old, *items);
                mark(*items, old);
                Log("cell %d %d: %zu built items; %zu changes, %zu cells to read again", next->second.at.x,
                    next->second.at.y, items->size(), count, changed.size());
                if (!items->empty()) {
                    const auto& [id, shape, at, angles, scale] = items->back();
                    Log("    the last is %08X at %.0f %.0f %.0f, turned %.2f %.2f %.2f", id, at[0], at[1], at[2],
                        angles[0], angles[1], angles[2]);
                }
            }
            seen[last] = std::move(*items);
        }
        if (!changed.empty()) {
            auto* cell = const_cast<Cell*>(*changed.begin());
            changed.erase(changed.begin());
            removeGrass(*manager, cell);
            std::size_t hidden = 0;
            ReadCell(*manager, cell, &hidden);
            Log("cell %d %d: read again, %zu plants hidden", loaded.at(cell).at.x, loaded.at(cell).at.y, hidden);
        }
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
        if (!ReadCell(*manager, &one->cell)) {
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
        if (!use || !*manager || !*reinterpret_cast<void**>(*manager + 0x60)) {
            return;
        }
        if (!cell || (cell->flags & 1) != 0 || !cell->position || !cell->world) {
            if (!shown.empty()) {
                HideAll();
            }
            shownWorld = nullptr;
            return;
        }
        UpdateBuilt();
        if (cells == 0) {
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

    // The one place of a pattern: the end of what matched, or null. 1.10.163 came from another
    // compiler than 1.10.980 and later, so most have a second pattern for it.
    const Byte* After(std::initializer_list<int> pattern, std::initializer_list<int> older = {})
    {
        for (const auto& one : { pattern, older }) {
            if (const auto found = Find(one); one.size() != 0 && found.size() == 1) {
                return found[0] + one.size();
            }
        }
        return nullptr;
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
        // Each ends right before the 4-byte offset of its last instruction.
        const auto* load = After({ 0x44, 0x38, 0x2D, -1, -1, -1, -1, 0x74, -1, 0x49, 0x8B, 0xD7, 0x48, 0x8B, 0xCB, 0xE8,
            -1, -1, -1, -1, 0x84, 0xC0, 0x75, -1, 0x49, 0x8B, 0xD7, 0x48, 0x8B, 0xCB, 0xE8 },
            { 0x44, 0x38, 0x35, -1, -1, -1, -1, 0x74, -1, 0x49, 0x8B, 0xD4, 0x48, 0x8B, 0xCB, 0xE8,
            -1, -1, -1, -1, 0x84, 0xC0, 0x75, -1, 0x49, 0x8B, 0xD4, 0x48, 0x8B, 0xCB, 0xE8 });
        const auto* detach = After({ 0x83, 0x78, 0x10, 0x00, 0x74, -1, 0x48, 0x8B, 0x0D, -1, -1, -1, -1, 0x48, 0x8B, 0xD7,
            0xE8 });
        // The end of the fade is the sum of two settings. The older game loads the range first and adds the
        // start; the newer one does it the other way round, and its pattern fits the older one too.
        const auto older = Find({ 0xF3, 0x0F, 0x10, 0x05, -1, -1, -1, -1, 0x0F, 0x57, 0xC9, 0xF3, 0x0F, 0x58, 0x05,
            -1, -1, -1, -1, 0xF3, 0x0F, 0x11, 0x41, 0x58 });
        const auto range = older.size() == 1 ? older : Find({ 0xF3, 0x0F, 0x58, 0x05, -1, -1, -1, -1, 0xF3, 0x0F, 0x11, 0x41,
            0x58 });
        const auto* tail = After({ 0x0F, 0x28, 0xD3, 0x0F, 0x57, 0xC9, 0xF3, 0x0F, 0x5D, 0x15, -1, -1, -1, -1, 0x0F, 0x57,
            0xC0, 0xE9 },
            { 0x0F, 0x2F, 0xD3, 0x76, 0x03, 0x0F, 0x28, 0xD3, 0x0F, 0x57, 0xC9, 0x0F, 0x57, 0xC0, 0xE9 });
        auto clear = Find({ 0x40, 0x53, 0x57, 0x41, 0x55, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x8B, 0x15, -1, -1, -1,
            -1, 0x4C, 0x8B, 0xF9, 0x65, 0x48, 0x8B, 0x04, 0x25, 0x58, 0, 0, 0, 0xB9, -1, -1, -1, -1, 0x4C, 0x8B, 0x2C, 0xD0 });
        if (clear.empty()) {
            clear = Find({ 0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83,
                0xEC, 0x20, 0x8B, 0x15, -1, -1, -1, -1, 0x65, 0x48, 0x8B, 0x04, 0x25, 0x58, 0, 0, 0, 0x4C, 0x8B, 0xF1, 0x4C,
                0x8B, 0x3C, 0xD0, 0xB9, -1, -1, -1, -1, 0x4C, 0x03, 0xF9, 0x41, 0x8B, 0x1F, 0x41, 0xC7, 0x07, 0x20, 0, 0, 0,
                0x49, 0x8B, 0x4E, 0x60, 0xE8 });
        }
        const auto* plants = After({ 0x44, 0x8B, 0x44, 0x24, 0x58, 0x48, 0x83, 0xC1, 0x08, 0x48, 0x8B, 0xD8, 0xE8 },
            { 0x44, 0x8B, 0x44, 0x24, 0x58, 0x48, 0x83, 0xC1, 0x08, 0x48, 0x8B, 0xD0, 0x48, 0x8B, 0xD8, 0xE8 });
        auto kind = Find({ 0x49, 0x8B, 0xCE, 0x48, 0x89, 0x44, 0x24, 0x20, 0xE8 });
        if (load) {
            const auto* start = Target(load);  // the reader has one of them
            std::erase_if(kind, [&](const Byte* at) { return at < start || at >= start + 0x440; });
        }
        std::map<Byte*, int> votes;
        for (const auto* at : Find({ 0x48, 0x8B, 0x05, -1, -1, -1, -1, 0x48, 0x85, 0xC0, 0x74, -1, 0x48, 0x8B, 0x88, 0xB8,
                 0, 0, 0 })) {
            ++votes[Target(at + 3)];
        }
        const auto person = std::ranges::max_element(votes, {}, [](const auto& one) { return one.second; });
        if (!load || !detach || range.size() != 1 || !tail || clear.size() != 1 || !plants || kind.size() != 1 ||
            votes.empty() || person->second < 2) {
            Log("this version of the game is not known: %d %d %zu %d %zu %d %zu %zu", load != nullptr, detach != nullptr,
                range.size(), tail != nullptr, clear.size(), plants != nullptr, kind.size(), votes.size());
            return false;
        }
        plantsCall = plants - 1;
        shapeCall = kind[0] + 8;
        readBytes = reinterpret_cast<ReadBytes>(Target(plants));
        makeShape = reinterpret_cast<MakeShape>(Target(shapeCall + 1));
        manager = reinterpret_cast<Byte**>(Target(detach - 8));
        clearShapes = reinterpret_cast<Clear>(const_cast<Byte*>(clear[0]));
        allowLoad = Target(load - 28);
        readGrass = reinterpret_cast<Read>(Target(load));
        removeGrass = reinterpret_cast<Remove>(Target(detach));
        fadeRange = reinterpret_cast<const float*>(Target(range[0] + 4));
        setFade = reinterpret_cast<SetFade>(Target(tail));
        player = reinterpret_cast<Byte**>(person->first);
        return true;
    }

    // Leads every direct call of `function` to `hook`, by a jump near the game; with
    // `only`, that one call.
    int Redirect(const void* function, const void* hook, const Byte* only = nullptr)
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
        const auto lead = [&](const Byte* at) {
            const auto offset = std::int32_t(stubs - (at + 5));
            DWORD old;
            VirtualProtect(const_cast<Byte*>(at + 1), 4, PAGE_EXECUTE_READWRITE, &old);
            std::memcpy(const_cast<Byte*>(at + 1), &offset, 4);
            VirtualProtect(const_cast<Byte*>(at + 1), 4, old, &old);
            ++count;
        };
        if (only) {
            lead(only);
        }
        for (std::size_t i = 0; !only && i + 5 <= code.size(); ++i) {
            const auto* at = code.data() + i;
            if (*at == 0xE8 && Target(at + 1) == function) {
                lead(at);
            }
        }
        stubs += 16;
        return count;
    }

    void ReadShapes()
    {
        FILE* file = std::fopen("Data\\Grass\\Settlement.ogcgrass", "rb");
        if (!file) {
            Log("no Data\\Grass\\Settlement.ogcgrass: grass stays in what players build");
            return;
        }
        std::vector<std::uint8_t> bytes(1 << 16);
        std::size_t size = 0;
        while (const auto got = std::fread(bytes.data() + size, 1, bytes.size() - size, file)) {
            size += got;
            if (size == bytes.size()) {
                bytes.resize(size * 2);
            }
        }
        std::fclose(file);
        if (auto read = settlement::Read({ bytes.data(), size })) {
            shapes = std::move(*read);
            Log("%zu items players can build", shapes.items.size());
        } else {
            Log("Settlement.ogcgrass is damaged, or of another version");
        }
    }

    // What was built belongs to one save.
    struct Message
    {
        const char* sender;
        std::uint32_t type;
    };
    void OnMessage(const Message* message)
    {
        constexpr std::uint32_t beforeLoad = 2, newGame = 8;
        if (message->type == beforeLoad || message->type == newGame) {
            const std::lock_guard lock(guard);
            built.clear();
        }
    }
    struct Messaging
    {
        std::uint32_t version;
        bool (*RegisterListener)(std::uint32_t plugin, const char* sender, void (*handler)(const Message*));
    };
}

struct F4SEInterface
{
    std::uint32_t f4se, runtime, editor, isEditor;
    void* (*QueryInterface)(std::uint32_t id);
    std::uint32_t (*GetPluginHandle)();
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
    const auto* base = reinterpret_cast<const Byte*>(GetModuleHandleA(nullptr));
    const auto from = [&](const void* at) { return unsigned(static_cast<const Byte*>(at) - base); };
    Log("reader %X, remover %X, clear %X, fade %X, range %X, plants %X, shape %X, manager %X, player %X, switch %X",
        from(reinterpret_cast<const void*>(readGrass)), from(reinterpret_cast<const void*>(removeGrass)),
        from(reinterpret_cast<const void*>(clearShapes)), from(reinterpret_cast<const void*>(setFade)), from(fadeRange),
        from(plantsCall), from(shapeCall), from(manager), from(player), from(allowLoad));
    const int reads = Redirect(reinterpret_cast<const void*>(readGrass), reinterpret_cast<const void*>(&OnRead));
    const int removes = Redirect(reinterpret_cast<const void*>(removeGrass), reinterpret_cast<const void*>(&OnRemove));
    ReadShapes();
    if (!shapes.items.empty()) {
        Redirect(nullptr, reinterpret_cast<const void*>(&OnReadBytes), plantsCall);
        Redirect(nullptr, reinterpret_cast<const void*>(&OnShape), shapeCall);
        if (const auto* messaging = static_cast<const Messaging*>(f4se->QueryInterface(1))) {
            messaging->RegisterListener(f4se->GetPluginHandle(), "F4SE", &OnMessage);
        }
    }
    const int clears = Redirect(reinterpret_cast<const void*>(clearShapes), reinterpret_cast<const void*>(&OnClear));
    Log("%d cells; calls: %d read, %d remove, %d clear", cells, reads, removes, clears);
    CloseHandle(CreateThread(nullptr, 0, &Tick, nullptr, 0, nullptr));
    return true;
}
