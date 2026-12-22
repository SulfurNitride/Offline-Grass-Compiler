// GrassCacheFNV: hands Fallout: New Vegas 1.4.0.525 the grass of a cache file
// (Data/Grass/*.fnvgrass, core/include/ogc/gamebryo/CacheFormat.h) instead of letting it make its
// own. The game still decides which chunks to show; it asks for one grass type
// in one chunk at a time, at the one call replaced here. What the cache does
// not know is left to the game.
//
// Around the 5 x 5 cells the game covers, it also shows grass on cells that are
// not loaded, thinner with distance. A cell that is complete when the player
// gets there stays; any other is taken away right before the game fills it.
//
// Addresses and argument lists: fnv_decomp 091be58, checked in the running game
// (docs/experiments/E-fnv-grass-injection.md).

#include "ogc/gamebryo/CacheFormat.h"
#include "Nvse.h"

#include <Windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <iterator>
#include <type_traits>
#include <cmath>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace ogc::gamebryo;

namespace
{
    struct Point
    {
        float x, y, z;
    };

    // The game's grass parameters; it copies them.
    struct GrassParameters
    {
        const char* model;
        std::uint32_t formId;
        float positionRange, heightRange, colorRange;
        float waveOffset;  // fWaveOffsetRange
        float wavePeriod;
        std::uint8_t flags[4];
    };
    static_assert(sizeof(GrassParameters) == 32);

    using CreateGrass = void(__cdecl*)(int cellX, int cellY, int quad, void* land,
        std::uint32_t seed, const Point* corner, void* node, Point camera,
        const GrassParameters* parameters, const float* densities, float fade, float range,
        std::uint32_t waterDistance, int waterState, float waterHeight,
        std::uint32_t minSlope, std::uint32_t maxSlope);
    using AddGrass = void(__cdecl*)(std::uint32_t seed, int cellX, int cellY, void* node,
        const GrassParameters* parameters, const Point* positions, const float* lights,
        std::uint32_t count);
    using LandWorldspace = const char*(__thiscall*)(void* land);
    using UpdateGrass = void(__cdecl*)(Point camera, Point direction, float angle);
    using RemoveFromCell = void(__cdecl*)(int cellX, int cellY);
    using GrassMap = const std::uint32_t*(__cdecl*)();
    // The model of a grass; starts loading it and returns null until it is there.
    using CachedGeometry = void*(__cdecl*)(const GrassParameters* parameters);
    using GridCell = const char*(__thiscall*)(void* tes, int cellX, int cellY);

    constexpr std::uintptr_t kCreateGrassCall = 0x0057DC1D;  // in UpdateGrassForCell
    constexpr std::uintptr_t kCreateGrass = 0x0057DE00;
    constexpr std::uintptr_t kAddGrass = 0x00B62DE0;
    constexpr std::uintptr_t kLandWorldspace = 0x005340B0;
    constexpr std::uintptr_t kUpdateGrassCalls[] = { 0x00451436, 0x00454822, 0x005B7170,
        0x00858F18, 0x0094C130 };
    // In UpdateGrass: the test that skips the outer ring of its 5 x 5 cells.
    constexpr std::uintptr_t kRingTest = 0x0057D3B9;
    constexpr std::uintptr_t kRemoveFromCell = 0x00B61570;
    constexpr std::uintptr_t kGrassMap = 0x00B61170;
    constexpr std::uintptr_t kGridCell = 0x00451900;
    constexpr std::uintptr_t kCachedGeometry = 0x00B61980;
    constexpr std::uintptr_t kStartFade = 0x011CA450 + 4;  // fGrassStartFadeDistance
    constexpr std::uintptr_t kFadeRange = 0x011CA498 + 4;  // fGrassFadeRange
    // The scene graph, its camera, and a scene object's place in the world.
    char** const kSceneGraph = reinterpret_cast<char**>(0x011DEB7C);
    constexpr std::size_t kCamera = 0xAC, kWorldPosition = 0x8C, kFlags = 0x30;
    constexpr std::uint32_t kHidden = 1;  // in the flags
    void** const kTes = reinterpret_cast<void**>(0x011DEA10);
    void** const kGrassNode = reinterpret_cast<void**>(0x011CA438);
    constexpr std::size_t kInterior = 0x34;       // in TES: the interior cell, or null
    constexpr std::size_t kCellWorldspace = 0xC0;
    constexpr int kGameRing = 2;                  // the game's square is 5 x 5
    constexpr std::size_t kFormId = 0x0C;  // in every form
    constexpr std::size_t kCellsKept = 64;  // read from the file and kept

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
            if (!cache->Read(&header, 1) || header.magic != kNewVegasMagic || header.version != kVersion) {
                Log("%s: not a grass cache of this version", path.c_str());
                return nullptr;
            }
            _fseeki64(cache->file_, 0, SEEK_END);
            cache->size_ = std::uint64_t(_ftelli64(cache->file_));
            const auto tables = sizeof header + std::uint64_t(header.grassCount) * sizeof(GrassEntry) +
                std::uint64_t(header.cellCount) * (sizeof(CellEntry) + sizeof(LowestLand));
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

        const std::vector<GrassEntry>& Grasses() const { return grasses_; }

        // The lowest land of a cell, or null. All are read at the first use.
        const std::int16_t* Land(int x, int y)
        {
            if (land_.empty() && !cells_.empty()) {
                land_.assign(cells_.size() * std::extent_v<LowestLand>, -32768);
                _fseeki64(file_, std::int64_t(sizeof(Header) + grasses_.size() * sizeof(GrassEntry) +
                    cells_.size() * sizeof(CellEntry)), SEEK_SET);
                if (!Read(land_.data(), land_.size())) {
                    land_.assign(land_.size(), -32768);
                }
            }
            const auto entry = Entry(x, y);
            return entry == cells_.end() ? nullptr :
                land_.data() + (entry - cells_.begin()) * std::ptrdiff_t(std::extent_v<LowestLand>);
        }

        std::uint32_t worldspace{};

    private:
        template <class T>
        bool Read(T* to, std::size_t count)
        {
            return count == 0 || std::fread(to, sizeof(T), count, file_) == count;
        }

        std::vector<CellEntry>::const_iterator Entry(int x, int y) const
        {
            const auto entry = std::lower_bound(cells_.begin(), cells_.end(), std::pair{ y, x },
                [](const CellEntry& cell, const std::pair<int, int>& key) {
                    return std::pair<int, int>{ cell.y, cell.x } < key;
                });
            return entry != cells_.end() && entry->x == x && entry->y == y ? entry : cells_.end();
        }

        std::unique_ptr<Cell> Load(int x, int y)
        {
            const auto entry = Entry(x, y);
            if (entry == cells_.end()) {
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
        std::vector<std::int16_t> land_;
        std::unordered_map<std::uint32_t, int> grassIndex_;
        std::list<std::pair<std::pair<int, int>, std::unique_ptr<Cell>>> recent_;
    };

    std::vector<std::unique_ptr<Cache>> caches;

    struct
    {
        std::uint64_t chunks, plants, leftToGame, farCells, farPlants;
        std::int64_t farTime, farLongest;  // microseconds
    } totals;

    std::int64_t Now()
    {
        // Integers: Direct3D 9 sets the x87 unit to single precision.
        LARGE_INTEGER frequency, now;
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        return now.QuadPart / frequency.QuadPart * 1000000 +
            now.QuadPart % frequency.QuadPart * 1000000 / frequency.QuadPart;
    }

    Cache* CacheOf(const char* worldspace)
    {
        if (!worldspace) {
            return nullptr;
        }
        const auto id = *reinterpret_cast<const std::uint32_t*>(worldspace + kFormId);
        for (const auto& cache : caches) {
            if (cache->worldspace == id) {
                return cache.get();
            }
        }
        return nullptr;
    }

    // The fractions of a position hold the ground normal.
    Point PointOf(const Plant& plant, const Cell& cell, float cornerX, float cornerY)
    {
        return { cornerX + float(plant.x) + float(plant.normal[0]) / 255.0f,
            cornerY + float(plant.y) + float(plant.normal[1]) / 255.0f,
            cell.baseHeight + float(plant.z) + float(plant.normal[2]) / 255.0f };
    }

    int CellOf(float position)
    {
        return int(position) / 4096 - (position < 0 ? 1 : 0);  // as the game
    }

    // Grass on the cells around the game's square.
    class FarGrass
    {
    public:
        int cells = 12;              // how far, in cells
        bool thin = true;
        float startFade = 0.6f;      // of the whole distance
        std::int64_t budget = 1000;  // microseconds a frame

        // Before the game updates its grass: give it the cells it covers, but
        // for those that have all their plants already. Making these again would
        // cost a visible pause at each cell border.
        void BeforeUpdate(const Point& camera)
        {
            centerX_ = CellOf(camera.x);
            centerY_ = CellOf(camera.y);
            known_ = true;
            Forget();
            for (auto it = shown_.begin(); it != shown_.end();) {
                it = Loaded(it->first) && it->second != kAll ? Remove(it) : std::next(it);
            }
        }

        // Once a frame.
        void Work()
        {
            Forget();
            auto* const tes = static_cast<char*>(*kTes);
            if (!known_ || !tes || *reinterpret_cast<void**>(tes + kInterior) || !*kGrassNode) {
                return;
            }
            const char* here = reinterpret_cast<GridCell>(kGridCell)(tes, centerX_, centerY_);
            auto* const cache =
                here ? CacheOf(*reinterpret_cast<const char* const*>(here + kCellWorldspace)) : nullptr;
            if (!cache) {
                if (here) {
                    Clear();
                }
                return;
            }
            if (cache != cache_) {
                Clear();
                cache_ = cache;
            }
            const auto start = Now();
            std::int64_t spent = 0;
            const auto more = [&] {
                spent = Now() - start;
                return spent < budget;
            };
            bool worked = false;
            for (auto it = shown_.begin(); it != shown_.end() && spent < budget;) {
                if (Ring(it->first) <= cells + 1) {
                    ++it;
                    continue;
                }
                it = Remove(it);
                worked = true;
                more();
            }
            if (adding_ && spent < budget) {
                worked = true;
                while (AddSlice() && more()) {}
                if (adding_ && waited_ != 0) {
                    return;  // for a model; the cells after this one would need it too
                }
            }
            // Nearest first.
            for (int ring = 1; ring <= cells && spent < budget; ++ring) {
                for (int y = -ring; y <= ring && spent < budget; ++y) {
                    for (int x = -ring; x <= ring && spent < budget;
                         x += y == -ring || y == ring ? 1 : 2 * ring) {
                        const Key key{ centerY_ + y, centerX_ + x };
                        const int share = Share(ring);
                        const auto old = shown_.find(key);
                        if ((old != shown_.end() && old->second == share) || Loaded(key)) {
                            continue;
                        }
                        // Also what the game left on a cell it no longer covers.
                        reinterpret_cast<RemoveFromCell>(kRemoveFromCell)(key.second, key.first);
                        shown_[key] = share;
                        worked = true;
                        Prepare(key, share);
                        while (more() && AddSlice()) {}
                        if (adding_) {
                            spent = budget;
                        }
                    }
                }
            }
            if (worked) {
                spent = Now() - start;
                totals.farTime += spent;
                totals.farLongest = std::max(totals.farLongest, spent);
            }
        }

        // Whether the plants of a cell the game covers are ours.
        bool Has(int cellX, int cellY) const
        {
            const auto cell = shown_.find({ cellY, cellX });
            return cell != shown_.end() && cell->second == kAll;
        }

        float Distance() const { return (float(cells) + 0.5f) * 4096; }
        void SeeWaveOffset(float value) { waveOffset_ = value; }

    private:
        using Key = std::pair<int, int>;  // y, x
        using Shown = std::map<Key, int>;

        int Ring(const Key& key) const
        {
            return std::max(std::abs(key.second - centerX_), std::abs(key.first - centerY_));
        }

        // The game fills this cell itself.
        bool Loaded(const Key& key) const
        {
            return Ring(key) <= kGameRing && *kTes &&
                reinterpret_cast<GridCell>(kGridCell)(*kTes, key.second, key.first);
        }

        // How many of 256 plants to show: the same number for the same area on
        // screen from the first ring outside the game's square on.
        int Share(int ring) const
        {
            const int full = kGameRing + 1;
            return !thin || ring <= full ? kAll : kAll * full * full / (ring * ring);
        }

        Shown::iterator Remove(Shown::iterator it)
        {
            reinterpret_cast<RemoveFromCell>(kRemoveFromCell)(it->first.second, it->first.first);
            adding_ = adding_ && it->first != cell_;
            return shown_.erase(it);
        }

        void Clear()
        {
            for (auto it = shown_.begin(); it != shown_.end();) {
                it = Remove(it);
            }
        }

        // The game drops all grass at once, as when entering a building.
        void Forget()
        {
            const bool empty = reinterpret_cast<GrassMap>(kGrassMap)()[3] == 0;
            if (empty || node_ != *kGrassNode) {
                shown_.clear();
                adding_ = false;
            }
            node_ = *kGrassNode;
        }

        // Reads a cell; AddSlice then gives it to the game.
        void Prepare(const Key& key, int share)
        {
            adding_ = false;
            const Cell* cell = cache_->Find(key.second, key.first);
            if (!cell) {
                return;
            }
            const auto& grasses = cache_->Grasses();
            points_.resize(grasses.size());
            lights_.resize(grasses.size());
            for (std::size_t grass = 0; grass < grasses.size(); ++grass) {
                points_[grass].clear();
                lights_[grass].clear();
            }
            const float x = float(key.second * 4096), y = float(key.first * 4096);
            for (const auto& chunk : cell->chunks) {
                const float cornerX = x + float(chunk.chunk % kChunksPerSide * kChunkSize);
                const float cornerY = y + float(chunk.chunk / kChunksPerSide * kChunkSize);
                for (std::uint32_t i = 0; i < chunk.plantCount; ++i) {
                    // A fixed order of the plants, so that fewer is a part of more.
                    const auto rank = (chunk.firstPlant + i) * 2654435761u >> 24;
                    if (int(rank) >= share) {
                        continue;
                    }
                    const auto& plant = cell->plants[chunk.firstPlant + i];
                    points_[chunk.grass].push_back(PointOf(plant, *cell, cornerX, cornerY));
                    lights_[chunk.grass].push_back(float(plant.light) / 255.0f);
                }
            }
            cell_ = key;
            grass_ = first_ = 0;
            waited_ = 0;
            adding_ = true;
            ++totals.farCells;
        }

        // Adds some plants of the prepared cell. False when it is complete, or has
        // to wait for a model.
        bool AddSlice()
        {
            const auto& grasses = cache_->Grasses();
            while (grass_ < grasses.size() && first_ >= points_[grass_].size()) {
                ++grass_;
                first_ = 0;
            }
            if (grass_ >= grasses.size()) {
                adding_ = false;
                return false;
            }
            // The game names grass by chunk corners; one unit off is never one.
            const auto seed = std::uint32_t(cell_.second * 4096 + 1) << 16 |
                (std::uint32_t(cell_.first * 4096 + 1) & 0xFFFF);
            const auto count = std::min(points_[grass_].size() - first_, kSlice);
            const auto& entry = grasses[grass_];
            const GrassParameters parameters{ entry.model, entry.formId, entry.positionRange,
                entry.heightRange, entry.colorRange, waveOffset_, entry.wavePeriod,
                { entry.flags[0], entry.flags[1], entry.flags[2], 0 } };
            // The game drops plants whose model is still loading.
            if (!reinterpret_cast<CachedGeometry>(kCachedGeometry)(&parameters)) {
                if (++waited_ <= kLongestWait) {
                    return false;
                }
                Log("%s does not load: not shown far away", entry.model);
                waited_ = 0;
                first_ = points_[grass_].size();
                return true;
            }
            waited_ = 0;
            reinterpret_cast<AddGrass>(kAddGrass)(seed, cell_.second, cell_.first, *kGrassNode,
                &parameters, points_[grass_].data() + first_, lights_[grass_].data() + first_,
                std::uint32_t(count));
            first_ += count;
            totals.farPlants += count;
            return true;
        }

        static constexpr int kLongestWait = 600;     // frames
        static constexpr int kAll = 256;             // a share
        static constexpr std::size_t kSlice = 1024;  // plants
        Shown shown_;  // cell -> share
        Cache* cache_{};
        void* node_{};
        int centerX_{}, centerY_{};
        bool known_{};
        float waveOffset_{ 1.75f };
        std::vector<std::vector<Point>> points_;
        std::vector<std::vector<float>> lights_;
        // The cell being added, and where in points_ to go on.
        bool adding_{};
        Key cell_{};
        std::size_t grass_{}, first_{};
        int waited_{};  // frames, for the model of grass_
    } farGrass;

    // Hides grass that the land hides anyway. The game draws up to 228 plants of
    // one type and cell at once; such a group is hidden as a whole.
    class Culling
    {
    public:
        bool on = true;
        bool nearestFirst = true;
        std::int64_t budget = 300;  // microseconds a frame

        void Work()
        {
            const char* scene = *kSceneGraph;
            const char* camera = scene ? *reinterpret_cast<char* const*>(scene + kCamera) : nullptr;
            auto* const tes = static_cast<char*>(*kTes);
            if (!(on || nearestFirst) || !camera || !tes || *reinterpret_cast<void**>(tes + kInterior)) {
                return;
            }
            eye_ = *reinterpret_cast<const Point*>(camera + kWorldPosition);
            if (rest_ > 0 && !Moved(sweepFrom_)) {
                --rest_;
                return;
            }
            rest_ = 0;
            if (next_ == 0) {
                sweepFrom_ = eye_;
            }
            const int x = CellOf(eye_.x), y = CellOf(eye_.y);
            const char* here = reinterpret_cast<GridCell>(kGridCell)(tes, x, y);
            auto* const cache =
                here ? CacheOf(*reinterpret_cast<const char* const*>(here + kCellWorldspace)) : nullptr;
            if (!cache) {
                return;
            }
            const auto start = Now();
            if (cache != cache_ || x != x_ || y != y_) {
                cache_ = cache;
                x_ = x;
                y_ = y;
                for (int i = 0; i < kSide * kSide; ++i) {
                    land_[i] = cache->Land(x + i % kSide - kReach, y + i / kSide - kReach);
                }
            }
            const auto* land = land_[kSide * kSide / 2];
            underground_ = land && eye_.z < float(land[
                int(eye_.y - float(y * 4096)) / kSquareSize * kSquaresPerSide +
                int(eye_.x - float(x * 4096)) / kSquareSize] * kHeightStep);
            // The groups after the last one looked at, then from the first again.
            unsigned at = 0;
            const unsigned from = next_;
            bool done = true;
            EachGroup([&](Group& group) {
                if (at++ < from) {
                    return true;
                }
                Look(group);
                next_ = at;
                done = Now() - start < budget;
                return done;
            });
            if (done) {
                next_ = 0;
                std::swap(hiddenPlants, counting_[0]);
                std::swap(allPlants, counting_[1]);
                counting_[0] = counting_[1] = 0;
                ++sweeps;
                // Standing still: look again only now and then.
                rest_ = Moved(sweepFrom_) ? 0 : kRest;
            }
            time += Now() - start;
            ++frames;
        }

        unsigned hiddenPlants{}, allPlants{}, sweeps{}, frames{};
        std::int64_t time{};

    private:
        struct Group
        {
            void* shape;
            char* node;
            void* data;
            void* property;
            std::uint16_t capacity, count;
            float (*plants)[4];
            std::uint32_t* chunks;
        };

        // The game's map from grass to its groups. `use` returns false to stop.
        template <class Use>
        static void EachGroup(const Use& use)
        {
            struct Item
            {
                Item *next, *previous;
                Group* group;
            };
            struct Node
            {
                Node* next;
                std::uint32_t grass;
                char* groups;
            };
            const auto* map = reinterpret_cast<GrassMap>(kGrassMap)();
            auto* const* buckets = reinterpret_cast<Node* const*>(map[2]);
            for (std::uint32_t i = 0; map[3] != 0 && i < map[1]; ++i) {
                for (auto* node = buckets[i]; node; node = node->next) {
                    auto* item = node->groups ? *reinterpret_cast<Item**>(node->groups + 0x20) : nullptr;
                    for (; item; item = item->next) {
                        if (item->group && item->group->node && !use(*item->group)) {
                            return;
                        }
                    }
                }
            }
        }

        void Look(Group& group)
        {
            bool visible = !on || underground_;
            for (int i = 0; i < group.count && !visible; i += kEvery) {
                visible = Sees(group.plants[i]);
            }
            visible = visible || Sees(group.plants[group.count ? group.count - 1 : 0]);
            auto& flags = *reinterpret_cast<std::uint32_t*>(group.node + kFlags);
            flags = visible ? flags & ~kHidden : flags | kHidden;
            counting_[0] += visible ? 0u : group.count;
            counting_[1] += group.count;
            if (nearestFirst && visible && group.count) {
                Sort(group);
            }
        }

        bool Moved(const Point& from) const
        {
            return std::abs(eye_.x - from.x) + std::abs(eye_.y - from.y) +
                std::abs(eye_.z - from.z) > kEyeMargin / 2;
        }

        bool Sees(const float* plant) const
        {
            const float z = eye_.z + kEyeMargin;
            const float dx = plant[0] - eye_.x, dy = plant[1] - eye_.y;
            const float dz = plant[2] + kPlantMargin - z;
            const int steps = int(std::sqrt(dx * dx + dy * dy)) / kSquareSize;
            const float left = float((x_ - kReach) * 4096), low = float((y_ - kReach) * 4096);
            for (int i = 1; i < steps; ++i) {
                const float part = float(i) / float(steps);
                const int x = int(eye_.x + dx * part - left), y = int(eye_.y + dy * part - low);
                if (x < 0 || y < 0 || x >= kSide * 4096 || y >= kSide * 4096) {
                    break;
                }
                const auto* land = land_[y / 4096 * kSide + x / 4096];
                if (land && z + dz * part < float(land[y % 4096 / kSquareSize * kSquaresPerSide +
                        x % 4096 / kSquareSize] * kHeightStep)) {
                    return false;
                }
            }
            return true;
        }

        void Sort(Group& group)
        {
            struct Plant4
            {
                float distance;
                std::uint32_t chunk;
                float at[4];
            };
            static std::vector<Plant4> order;
            order.resize(group.count);
            for (int i = 0; i < group.count; ++i) {
                const float dx = group.plants[i][0] - eye_.x, dy = group.plants[i][1] - eye_.y;
                order[i].distance = dx * dx + dy * dy;
                order[i].chunk = group.chunks[i];
                std::memcpy(order[i].at, group.plants[i], 16);
            }
            std::sort(order.begin(), order.end(),
                [](const auto& a, const auto& b) { return a.distance < b.distance; });
            for (int i = 0; i < group.count; ++i) {
                group.chunks[i] = order[i].chunk;
                std::memcpy(group.plants[i], order[i].at, 16);
            }
        }

        static constexpr int kReach = 12, kSide = 2 * kReach + 1;  // cells
        static constexpr int kRest = 30;             // frames
        static constexpr int kEvery = 4;             // look at every fourth plant
        static constexpr float kEyeMargin = 64;      // the player climbs and jumps
        static constexpr float kPlantMargin = 120;   // the plants' height and more

        Point eye_{};
        Cache* cache_{};
        int x_{}, y_{};
        const std::int16_t* land_[kSide * kSide]{};
        unsigned next_{}, counting_[2]{};
        Point sweepFrom_{};  // the eye at the start of this sweep
        int rest_{};         // frames
        bool underground_{};  // or in a hole of the land: hide nothing
    } culling;

    UpdateGrass gameUpdateGrass[std::size(kUpdateGrassCalls)];

    template <std::size_t Call>
    void __cdecl OnUpdateGrass(Point camera, Point direction, float angle)
    {
        farGrass.BeforeUpdate(camera);
        // The game saves these two settings, so they change only for this call.
        auto& start = *reinterpret_cast<float*>(kStartFade);
        auto& range = *reinterpret_cast<float*>(kFadeRange);
        const float startBefore = start, rangeBefore = range;
        const float end = std::max(farGrass.Distance(), start + range);
        start = std::max(start, farGrass.Distance() * farGrass.startFade);
        range = std::max(end - start, 1.0f);
        gameUpdateGrass[Call](camera, direction, angle);
        start = startBefore;
        range = rangeBefore;
    }

    bool AddFromCache(int cellX, int cellY, void* land, std::uint32_t seed, const Point& corner,
        void* node, const GrassParameters* parameters)
    {
        auto* const cache = CacheOf(reinterpret_cast<LandWorldspace>(kLandWorldspace)(land));
        if (!cache) {
            return false;
        }
        farGrass.SeeWaveOffset(parameters->waveOffset);
        const int grass = cache->Grass(*parameters);
        const Cell* cell = grass < 0 ? nullptr : cache->Find(cellX, cellY);
        if (!cell) {
            return false;
        }
        if (farGrass.Has(cellX, cellY)) {
            return true;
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
                points[i] = PointOf(plant, *cell, corner.x, corner.y);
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

    void Write(std::uintptr_t at, const void* bytes, std::size_t size)
    {
        DWORD old;
        auto* const to = reinterpret_cast<void*>(at);
        VirtualProtect(to, size, PAGE_EXECUTE_READWRITE, &old);
        std::memcpy(to, bytes, size);
        VirtualProtect(to, size, old, &old);
    }

    // What a `call` goes to; 0 if there is none at `at`.
    std::uintptr_t Target(std::uintptr_t at)
    {
        const auto* code = reinterpret_cast<const std::uint8_t*>(at);
        std::int32_t offset;
        std::memcpy(&offset, code + 1, 4);
        return code[0] == 0xE8 ? at + 5 + std::uintptr_t(offset) : 0;
    }

    void Redirect(std::uintptr_t at, std::uintptr_t to)
    {
        const auto offset = std::int32_t(to - at - 5);
        Write(at + 1, &offset, 4);
    }

    template <std::size_t... Call>
    void InstallFar(std::index_sequence<Call...>)
    {
        bool expected = ((Target(kUpdateGrassCalls[Call]) != 0) && ...);
        // cmp [row], 0 as shipped; a jump over the tests when a mod widened it.
        constexpr std::uint8_t shipped[] = { 0x83, 0x7D, 0xC8, 0x00 };
        constexpr std::uint8_t widened[] = { 0xEB, 0x1A };
        const auto* ring = reinterpret_cast<const void*>(kRingTest);
        const bool narrow = std::memcmp(ring, shipped, sizeof shipped) == 0;
        expected = expected && (narrow || std::memcmp(ring, widened, sizeof widened) == 0);
        if (!expected) {
            Log("the game's grass update is not as expected: no distant grass");
            farGrass.cells = 0;
            return;
        }
        if (narrow) {
            Write(kRingTest, widened, sizeof widened);
        }
        ((gameUpdateGrass[Call] = reinterpret_cast<UpdateGrass>(Target(kUpdateGrassCalls[Call])),
             Redirect(kUpdateGrassCalls[Call],
                 reinterpret_cast<std::uintptr_t>(&OnUpdateGrass<Call>))), ...);
        Log("distant grass up to %d cells away", farGrass.cells);
    }

    void ReadSettings()
    {
        const char* file = ".\\Data\\NVSE\\Plugins\\GrassCacheFNV.ini";
        const auto number = [&](const char* name, int normal, int low, int high) {
            return std::clamp(int(GetPrivateProfileIntA("DistantGrass", name, normal, file)), low, high);
        };
        farGrass.cells = number("Cells", farGrass.cells, 0, 20);
        farGrass.thin = number("ThinWithDistance", 1, 0, 1) != 0;
        farGrass.startFade = float(number("StartFadePercent", 60, 0, 99)) / 100.0f;
        farGrass.budget = number("MicrosecondsPerFrame", 1000, 100, 20000);
        culling.on = GetPrivateProfileIntA("Performance", "HideBehindHills", 1, file) != 0;
        culling.nearestFirst = GetPrivateProfileIntA("Performance", "NearestFirst", 1, file) != 0;
    }

    void Install()
    {
        ReadSettings();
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
        const auto create = Target(kCreateGrassCall);
        if (create == 0) {
            Log("the game's code is not as expected: nothing changed");
            caches.clear();
            return;
        }
        if (create != kCreateGrass) {
            Log("another plugin hooks grass creation (%08X); it gets what the cache lacks",
                unsigned(create));
        }
        gameCreateGrass = reinterpret_cast<CreateGrass>(create);
        Redirect(kCreateGrassCall, reinterpret_cast<std::uintptr_t>(&OnCreateGrass));
        if (farGrass.cells > kGameRing) {
            InstallFar(std::make_index_sequence<std::size(kUpdateGrassCalls)>{});
        }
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
            return;
        }
        if (!caches.empty() && farGrass.cells > kGameRing) {
            farGrass.Work();
        }
        if (!caches.empty()) {
            culling.Work();
        }
        if (frames % 3600 == 0 && !caches.empty()) {
            Log("%llu chunks and %llu plants from the cache, %llu chunks left to the game",
                totals.chunks, totals.plants, totals.leftToGame);
            Log("distant: %llu cells, %llu plants added in %lld ms, at most %lld us in a frame",
                totals.farCells, totals.farPlants, totals.farTime / 1000, totals.farLongest);
            Log("behind hills: %u of %u plants hidden; %lld us a frame, %u frames a sweep",
                culling.hiddenPlants, culling.allPlants, culling.time / std::max(1u, culling.frames),
                culling.frames / std::max(1u, culling.sweeps));
            culling.time = 0;
            culling.frames = culling.sweeps = 0;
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
