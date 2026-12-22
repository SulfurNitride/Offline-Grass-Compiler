// GrassCacheFNV: hands Fallout: New Vegas 1.4.0.525 the grass of a cache file
// (Data/Grass/*.fnvgrass, shared/CacheFormat.h) instead of letting it make its
// own. The game still decides which chunks to show; it asks for one grass type
// in one chunk at a time, at the one call replaced here. What the cache does
// not know is left to the game.
//
// Addresses and argument lists: fnv_decomp 091be58, checked in the running game
// (docs/experiments/E-fnv-grass-injection.md).

#include "CacheFormat.h"
#include "Nvse.h"

#include <Windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

using namespace fnvgrass;

namespace
{
    struct Point
    {
        float x, y, z;
    };

    // The words of the game's grass parameters used here.
    struct GrassParameters
    {
        const char* model;
        std::uint32_t formId;
    };

    using CreateGrass = void(__cdecl*)(int cellX, int cellY, int quad, void* land,
        std::uint32_t seed, const Point* corner, void* node, Point camera,
        const GrassParameters* parameters, const float* densities, float fade, float range,
        std::uint32_t waterDistance, int waterState, float waterHeight,
        std::uint32_t minSlope, std::uint32_t maxSlope);
    using AddGrass = void(__cdecl*)(std::uint32_t seed, int cellX, int cellY, void* node,
        const GrassParameters* parameters, const Point* positions, const float* lights,
        std::uint32_t count);
    using LandWorldspace = const char*(__thiscall*)(void* land);

    constexpr std::uintptr_t kCreateGrassCall = 0x0057DC1D;  // in UpdateGrassForCell
    constexpr std::uintptr_t kCreateGrass = 0x0057DE00;
    constexpr std::uintptr_t kAddGrass = 0x00B62DE0;
    constexpr std::uintptr_t kLandWorldspace = 0x005340B0;
    constexpr std::size_t kFormId = 0x0C;  // in every form
    constexpr std::size_t kCellsKept = 64;

    FILE* logFile;
    CreateGrass gameCreateGrass;

    void Log(const char* format, ...)
    {
        if (!logFile) {
            return;
        }
        va_list arguments;
        va_start(arguments, format);
        std::vfprintf(logFile, format, arguments);
        va_end(arguments);
        std::fputc('\n', logFile);
        std::fflush(logFile);
    }

    struct Cell
    {
        float baseHeight{};
        std::vector<ChunkEntry> chunks;
        std::vector<Plant> plants;
    };

    class Cache
    {
    public:
        static std::unique_ptr<Cache> Open(const std::string& path)
        {
            auto cache = std::make_unique<Cache>();
            cache->path_ = path;
            cache->file_ = std::fopen(path.c_str(), "rb");
            if (!cache->file_) {
                Log("%s: cannot open", path.c_str());
                return nullptr;
            }
            Header header{};
            if (!cache->Read(&header, 1) || header.magic != kMagic || header.version != kVersion) {
                Log("%s: not a grass cache of this version", path.c_str());
                return nullptr;
            }
            _fseeki64(cache->file_, 0, SEEK_END);
            cache->size_ = std::uint64_t(_ftelli64(cache->file_));
            const auto tables = sizeof header + std::uint64_t(header.grassCount) * sizeof(GrassEntry) +
                std::uint64_t(header.cellCount) * sizeof(CellEntry);
            if (tables > cache->size_) {
                Log("%s: incomplete", path.c_str());
                return nullptr;
            }
            _fseeki64(cache->file_, sizeof header, SEEK_SET);
            cache->worldspace = header.worldspace;
            cache->grasses_.resize(header.grassCount);
            cache->cells_.resize(header.cellCount);
            if (!cache->Read(cache->grasses_.data(), cache->grasses_.size()) ||
                !cache->Read(cache->cells_.data(), cache->cells_.size())) {
                Log("%s: cannot read", path.c_str());
                return nullptr;
            }
            Log("%s: worldspace %08X, %u grass types, %u cells", path.c_str(), header.worldspace,
                header.grassCount, header.cellCount);
            return cache;
        }

        ~Cache()
        {
            if (file_) {
                std::fclose(file_);
            }
        }

        // The index of a grass, or -1 if the cache was built for another one.
        int Grass(const GrassParameters& parameters)
        {
            const auto known = grassIndex_.find(parameters.formId);
            if (known != grassIndex_.end()) {
                return known->second;
            }
            int index = -1;
            for (std::size_t i = 0; i < grasses_.size(); ++i) {
                if (grasses_[i].formId == parameters.formId && parameters.model &&
                    _strnicmp(grasses_[i].model, parameters.model, sizeof grasses_[i].model) == 0) {
                    index = int(i);
                }
            }
            if (index < 0) {
                Log("grass %08X %s is not in the cache: left to the game", parameters.formId,
                    parameters.model ? parameters.model : "");
            }
            grassIndex_.emplace(parameters.formId, index);
            return index;
        }

        // A cell of the cache, or null if it was not built or cannot be read.
        const Cell* Find(int x, int y)
        {
            const auto key = std::pair{ y, x };
            for (auto it = recent_.begin(); it != recent_.end(); ++it) {
                if (it->first == key) {
                    recent_.splice(recent_.begin(), recent_, it);
                    return recent_.front().second.get();
                }
            }
            auto cell = Load(x, y);
            recent_.emplace_front(key, std::move(cell));
            if (recent_.size() > kCellsKept) {
                recent_.pop_back();
            }
            return recent_.front().second.get();
        }

        std::uint32_t worldspace{};

    private:
        template <class T>
        bool Read(T* to, std::size_t count)
        {
            return count == 0 || std::fread(to, sizeof(T), count, file_) == count;
        }

        std::unique_ptr<Cell> Load(int x, int y)
        {
            const auto entry = std::lower_bound(cells_.begin(), cells_.end(), std::pair{ y, x },
                [](const CellEntry& cell, const std::pair<int, int>& key) {
                    return std::pair<int, int>{ cell.y, cell.x } < key;
                });
            if (entry == cells_.end() || entry->x != x || entry->y != y) {
                return nullptr;
            }
            const auto bytes = std::uint64_t(entry->chunkCount) * sizeof(ChunkEntry) +
                std::uint64_t(entry->plantCount) * sizeof(Plant);
            auto cell = std::make_unique<Cell>();
            bool ok = entry->offset + bytes <= size_;
            if (ok) {
                cell->baseHeight = entry->baseHeight;
                cell->chunks.resize(entry->chunkCount);
                cell->plants.resize(entry->plantCount);
                ok = _fseeki64(file_, entry->offset, SEEK_SET) == 0 &&
                    Read(cell->chunks.data(), cell->chunks.size()) &&
                    Read(cell->plants.data(), cell->plants.size());
            }
            for (const auto& chunk : cell->chunks) {
                ok = ok && std::uint64_t(chunk.firstPlant) + chunk.plantCount <= cell->plants.size();
            }
            if (!ok) {
                Log("%s: cell %d %d cannot be read: left to the game", path_.c_str(), x, y);
                return nullptr;
            }
            return cell;
        }

        std::string path_;
        FILE* file_{};
        std::uint64_t size_{};
        std::vector<GrassEntry> grasses_;
        std::vector<CellEntry> cells_;
        std::unordered_map<std::uint32_t, int> grassIndex_;
        std::list<std::pair<std::pair<int, int>, std::unique_ptr<Cell>>> recent_;
    };

    std::vector<std::unique_ptr<Cache>> caches;

    struct
    {
        std::uint64_t chunks, plants, leftToGame;
    } totals;

    bool AddFromCache(int cellX, int cellY, void* land, std::uint32_t seed, const Point& corner,
        void* node, const GrassParameters* parameters)
    {
        const char* worldspace = reinterpret_cast<LandWorldspace>(kLandWorldspace)(land);
        if (!worldspace) {
            return false;
        }
        const auto id = *reinterpret_cast<const std::uint32_t*>(worldspace + kFormId);
        const auto cache = std::find_if(caches.begin(), caches.end(),
            [&](const auto& entry) { return entry->worldspace == id; });
        if (cache == caches.end()) {
            return false;
        }
        const int grass = (*cache)->Grass(*parameters);
        const Cell* cell = grass < 0 ? nullptr : (*cache)->Find(cellX, cellY);
        if (!cell) {
            return false;
        }
        const int chunkX = (int(corner.x) - cellX * 4096) / kChunkSize;
        const int chunkY = (int(corner.y) - cellY * 4096) / kChunkSize;
        for (const auto& chunk : cell->chunks) {
            if (chunk.chunk != chunkY * kChunksPerSide + chunkX || chunk.grass != grass) {
                continue;
            }
            // The game passes counts in 16 bits.
            const auto count = std::min(chunk.plantCount, 0xFFFFu);
            static std::vector<Point> points;
            static std::vector<float> lights;
            points.resize(count);
            lights.resize(count);
            for (std::uint32_t i = 0; i < count; ++i) {
                const auto& plant = cell->plants[chunk.firstPlant + i];
                // The fractions of a position hold the ground normal.
                points[i] = { corner.x + float(plant.x) + float(plant.normal[0]) / 255.0f,
                    corner.y + float(plant.y) + float(plant.normal[1]) / 255.0f,
                    cell->baseHeight + float(plant.z) + float(plant.normal[2]) / 255.0f };
                lights[i] = float(plant.light) / 255.0f;
            }
            if (count != 0) {
                reinterpret_cast<AddGrass>(kAddGrass)(seed, cellX, cellY, node, parameters,
                    points.data(), lights.data(), count);
            }
            totals.plants += count;
            break;
        }
        ++totals.chunks;
        return true;
    }

    void __cdecl OnCreateGrass(int cellX, int cellY, int quad, void* land, std::uint32_t seed,
        const Point* corner, void* node, Point camera, const GrassParameters* parameters,
        const float* densities, float fade, float range, std::uint32_t waterDistance,
        int waterState, float waterHeight, std::uint32_t minSlope, std::uint32_t maxSlope)
    {
        if (!AddFromCache(cellX, cellY, land, seed, *corner, node, parameters)) {
            ++totals.leftToGame;
            gameCreateGrass(cellX, cellY, quad, land, seed, corner, node, camera, parameters,
                densities, fade, range, waterDistance, waterState, waterHeight, minSlope, maxSlope);
        }
    }

    void Install()
    {
        WIN32_FIND_DATAA found;
        const HANDLE search = FindFirstFileA("Data\\Grass\\*.fnvgrass", &found);
        if (search != INVALID_HANDLE_VALUE) {
            do {
                if (auto cache = Cache::Open(std::string("Data\\Grass\\") + found.cFileName)) {
                    caches.push_back(std::move(cache));
                }
            } while (FindNextFileA(search, &found));
            FindClose(search);
        }
        if (caches.empty()) {
            Log("no grass caches in Data\\Grass: nothing changed");
            return;
        }
        const auto* code = reinterpret_cast<const std::uint8_t*>(kCreateGrassCall);
        std::int32_t offset;
        std::memcpy(&offset, code + 1, 4);
        const auto target = kCreateGrassCall + 5 + std::uintptr_t(offset);
        if (code[0] != 0xE8) {
            Log("the game's code is not as expected at %08X: nothing changed",
                unsigned(kCreateGrassCall));
            caches.clear();
            return;
        }
        if (target != kCreateGrass) {
            Log("another plugin hooks grass creation (%08X); it gets what the cache lacks",
                unsigned(target));
        }
        gameCreateGrass = reinterpret_cast<CreateGrass>(target);
        offset = std::int32_t(reinterpret_cast<std::uintptr_t>(&OnCreateGrass) - kCreateGrassCall - 5);
        DWORD old;
        auto* patch = reinterpret_cast<void*>(kCreateGrassCall + 1);
        VirtualProtect(patch, 4, PAGE_EXECUTE_READWRITE, &old);
        std::memcpy(patch, &offset, 4);
        VirtualProtect(patch, 4, old, &old);
        Log("grass comes from the cache");
    }

    void OnMessage(NvseMessage* message)
    {
        static unsigned frames;
        if (message->type != kMainGameLoop) {
            return;
        }
        if (frames++ == 0) {
            Install();
        } else if (frames % 3600 == 0 && !caches.empty()) {
            Log("%llu chunks and %llu plants from the cache, %llu chunks left to the game",
                totals.chunks, totals.plants, totals.leftToGame);
        }
    }
}

extern "C" __declspec(dllexport) bool NVSEPlugin_Query(const NvseInterface* nvse, PluginInfo* info)
{
    info->infoVersion = 1;
    info->name = "GrassCacheFNV";
    info->version = 1;
    return !nvse->isEditor && nvse->runtimeVersion == kRuntime_1_4_0_525;
}

extern "C" __declspec(dllexport) bool NVSEPlugin_Load(const NvseInterface* nvse)
{
    logFile = std::fopen("Data\\NVSE\\Plugins\\GrassCacheFNV.log", "w");
    auto* messaging = static_cast<NvseMessaging*>(nvse->QueryInterface(kMessagingInterface));
    return messaging && messaging->RegisterListener(nvse->GetPluginHandle(), "NVSE", OnMessage);
}
