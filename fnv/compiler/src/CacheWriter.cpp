#include "CacheWriter.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace fnvgrass
{
    namespace
    {
        void FillLowestLand(LowestLand& lowest, const World& world, const CellCoordinates& cell)
        {
            constexpr int side = 33, step = kSquareSize / 128;  // vertices
            const auto land = world.lands.find(cell);
            for (int square = 0; square < kSquaresPerSide * kSquaresPerSide; ++square) {
                float low = std::numeric_limits<float>::max();
                for (int y = 0; y <= step && land != world.lands.end(); ++y) {
                    for (int x = 0; x <= step; ++x) {
                        low = std::min(low, land->second.heights[std::size_t(
                            (square / kSquaresPerSide * step + y) * side +
                            square % kSquaresPerSide * step + x)]);
                    }
                }
                lowest[square] = land == world.lands.end() ? std::int16_t(-32768) :
                    std::int16_t(std::clamp(std::floor(low / kHeightStep), -32768.0f, 32767.0f));
            }
        }
    }

    std::size_t WriteCache(const std::filesystem::path& path, const World& world,
        const std::vector<CellCoordinates>& cells, const std::vector<PlacedCell>& placed)
    {
        // Every grass and every cell built, also those without plants: the
        // plugin leaves to the game only what is not in the file.
        std::string bytes;
        const auto append = [&](const auto& value) {
            bytes.append(reinterpret_cast<const char*>(&value), sizeof value);
        };
        append(Header{ kMagic, kVersion, world.formId, std::uint32_t(world.grasses.size()),
            std::uint32_t(cells.size()) });
        std::map<std::uint32_t, std::uint16_t> index;
        for (const auto& [id, grass] : world.grasses) {
            GrassEntry entry{};
            entry.formId = id;
            const auto& data = grass.record.data;
            entry.positionRange = data.positionRange;
            entry.heightRange = data.heightRange;
            entry.colorRange = data.colorRange;
            entry.wavePeriod = data.wavePeriod;
            entry.flags[0] = (data.flags & ogc::kGrassVertexLighting) != 0;
            entry.flags[1] = (data.flags & ogc::kGrassUniformScale) != 0;
            entry.flags[2] = (data.flags & ogc::kGrassFitToSlope) != 0;
            auto model = grass.record.model;
            for (auto& c : model) {
                c = c == '/' ? '\\' : char(std::tolower(static_cast<unsigned char>(c)));
            }
            if (model.size() >= sizeof entry.model) {
                throw std::runtime_error("grass model path too long: " + model);
            }
            std::memcpy(entry.model, model.data(), model.size());
            append(entry);
            index.emplace(id, std::uint16_t(index.size()));
        }
        std::size_t offset = bytes.size() + cells.size() * (sizeof(CellEntry) + sizeof(LowestLand));
        for (std::size_t i = 0; i < cells.size(); ++i) {
            std::size_t plants = 0;
            for (const auto& chunk : placed[i].chunks) plants += chunk.plants.size();
            if (offset > std::numeric_limits<std::int32_t>::max()) {
                throw std::runtime_error("the cache would be over 2 GB; lower --density");
            }
            append(CellEntry{ std::int16_t(cells[i].second), std::int16_t(cells[i].first),
                std::uint32_t(offset), std::uint32_t(placed[i].chunks.size()),
                std::uint32_t(plants), placed[i].baseHeight });
            offset += placed[i].chunks.size() * sizeof(ChunkEntry) + plants * sizeof(Plant);
        }
        for (const auto& cell : cells) {
            LowestLand lowest;
            FillLowestLand(lowest, world, cell);
            append(lowest);
        }
        for (const auto& cell : placed) {
            std::uint32_t first = 0;
            for (const auto& chunk : cell.chunks) {
                const auto count = std::uint32_t(chunk.plants.size());
                append(ChunkEntry{ chunk.chunk, index.at(chunk.grass), first, count });
                first += count;
            }
            for (const auto& chunk : cell.chunks) {
                bytes.append(reinterpret_cast<const char*>(chunk.plants.data()),
                    chunk.plants.size() * sizeof(Plant));
            }
        }
        if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path());
        auto temporary = path;
        temporary += ".tmp";
        {
            std::ofstream file(temporary, std::ios::binary);
            file.write(bytes.data(), std::streamsize(bytes.size()));
            file.flush();
            if (!file) throw std::runtime_error("cannot write " + temporary.string());
        }
        std::filesystem::rename(temporary, path);
        return bytes.size();
    }
}
