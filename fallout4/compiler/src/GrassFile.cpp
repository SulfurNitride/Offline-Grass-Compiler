#include "ogc/fallout4/GrassFile.h"

#include "ogc/cgid/Cgid.h"
#include "ogc/cgid/GrassCacheFilename.h"
#include "ogc/grass/BaseLandCompiler.h"

#include <algorithm>
#include <iterator>
#include <stdexcept>

namespace ogc::fallout4
{
    namespace
    {
        constexpr std::size_t kWords = 16;  // of one plant

        // SplitMix64
        std::uint64_t Mix(std::uint64_t value)
        {
            value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ull;
            value = (value ^ (value >> 27)) * 0x94D049BB133111EBull;
            return value ^ (value >> 31);
        }

        class Draws
        {
        public:
            Draws(std::uint64_t grass, const PatchInput& patch) : state_(Mix(grass))
            {
                // The corner is a multiple of 256: whole numbers.
                for (const float corner : patch.corner) {
                    state_ = Mix(state_ + 0x9E3779B97F4A7C15ull +
                        static_cast<std::uint64_t>(static_cast<std::int64_t>(corner)));
                }
            }

            std::int32_t operator()()
            {
                state_ += 0x9E3779B97F4A7C15ull;
                return static_cast<std::int32_t>((Mix(state_) >> 32) % 0x7FFF);  // 0..0x7FFE
            }

        private:
            std::uint64_t state_;
        };
    }

    GrassFile BuildGrassFile(const gamebryo::World& world, gamebryo::CellCoordinates cell,
        const Settings& settings, const GrassModels& models, const Tables& tables, const Allowed& allowed)
    {
        GrassFile result;
        const auto patches = PatchesOfCell(world, cell, settings);
        if (patches.empty()) {
            return result;
        }
        struct Type
        {
            CgidGrassType file;
            std::uint32_t capacity{};
            std::vector<std::uint16_t> words;  // of this quadrant
        };
        std::vector<Type> types;  // as the game meets them
        std::map<std::uint32_t, std::size_t> places;
        const auto block = ComputeGrassBlockOrigin({ cell.second, cell.first });
        const auto flush = [&] {
            for (auto& type : types) {
                auto groups = BuildCgidPatchesForFlushedBatch(type.words, kWords, type.capacity, block, 0);
                if (!groups) {
                    throw std::runtime_error(groups.error);
                }
                std::ranges::move(groups.value, std::back_inserter(type.file.patches));
                type.words.clear();
            }
        };

        const auto& land = world.lands.at(cell);
        std::uint8_t quadrant = 0;
        std::vector<std::uint16_t> words;
        for (const auto& patch : patches) {
            if (patch.quadrant != quadrant) {
                flush();
                quadrant = patch.quadrant;
            }
            const auto model = models.find(patch.grass);
            if (model == models.end()) {
                continue;
            }
            const auto& grass = world.grasses.at(patch.grass);
            words.clear();
            PlacePatch(patch.input, *land.record, land.heights, tables.random, tables.slopes,
                Draws(grass.key, patch.input), words,
                [&](const std::array<float, 3>& position, const std::array<float, 3>& normal) {
                    const bool keep = !allowed || allowed(patch.grass, position, normal);
                    result.blocked += !keep;
                    return keep;
                });
            if (words.empty()) {
                continue;
            }
            const auto [place, added] = places.emplace(patch.grass, types.size());
            if (added) {
                const auto capacity = ComputeCgidGroupCapacity(model->second.triangles, model->second.vertices);
                if (!capacity) {
                    throw std::runtime_error(capacity.error);
                }
                types.push_back({ BuildCgidGrassType(grass.record, patch.grass), capacity.value, {} });
            }
            auto& type = types[place->second];
            // The game leaves out a patch that would not fit (0x17D6BC0), as Skyrim does.
            if (!CanAppendGrassQuadrantInstances(type.words.size() / kWords, words.size() / kWords)) {
                result.dropped += words.size() / kWords;
                continue;
            }
            type.words.insert(type.words.end(), words.begin(), words.end());
            result.plants += words.size() / kWords;
        }
        flush();

        CgidFile file;
        for (auto& type : types) {
            file.grassTypes.push_back(std::move(type.file));
        }
        auto bytes = EncodeCgid(file);
        if (!bytes) {
            throw std::runtime_error(bytes.error);
        }
        result.bytes = std::move(bytes.value);
        return result;
    }

    std::string GrassFileName(const std::string& worldspace, gamebryo::CellCoordinates cell)
    {
        const auto name = BuildGrassCacheFilename(worldspace, cell.second, cell.first);
        if (!name) {
            throw std::runtime_error(name.error);
        }
        return std::filesystem::path(name.filename).replace_extension(".gid").string();
    }
}
