// Compares the records reader and the land sampling with a run of the game
// recorded by fallout-nv/oracle: grass types and densities per chunk, and the height,
// normal and light under every plant.
//
//   fnv_capture_check CAPTURE_FOLDER WORLDSPACE PLUGIN...
#include "NewVegas.h"

#include "ogc/gamebryo/Placement.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>

using namespace ogc::gamebryo;

int main(int argc, char** argv)
try {
    if (argc < 4) return std::puts("usage: fnv_capture_check FOLDER WORLDSPACE PLUGIN..."), 2;
    const std::string folder = argv[1];
    const auto world = LoadWorld(NewVegas(), { argv + 3, argv + argc }, argv[2]);
    for (const auto& [note, count] : world.notes) std::cout << "note: " << count << " " << note << "\n";
    std::cout << world.lands.size() << " cells, " << world.objects.size() << " objects\n";
    std::ifstream table(folder + "/chunks.csv"), file(folder + "/positions.bin", std::ios::binary);
    std::string line;
    std::getline(table, line);
    std::map<std::string, std::size_t> column;
    {
        std::istringstream names(line);
        for (std::string name; std::getline(names, name, ',');) column.emplace(name, column.size());
    }
    std::set<std::string> seen;
    std::map<std::string, std::size_t> counts;
    std::map<int, std::size_t> heightError;
    double worstNormal = 0, worstLight = 0;
    while (std::getline(table, line)) {
        std::vector<std::string> cells;
        std::istringstream values(line);
        for (std::string value; std::getline(values, value, ',');) cells.push_back(value);
        const auto text = [&](const char* name) { return cells.at(column.at(name)); };
        const auto number = [&](const char* name) { return std::strtod(text(name).c_str(), nullptr); };
        if (text("label") == "replace") continue;
        const int x = int(number("x")), y = int(number("y"));
        const int cellX = int(number("cell_x")), cellY = int(number("cell_y"));
        const auto land = world.lands.find({ cellY, cellX });
        if (land == world.lands.end()) {
            ++counts["chunk: no land"];
            continue;
        }
        const auto id = std::uint32_t(std::strtoul(text("p1").c_str(), nullptr, 16));
        if (seen.insert(text("seed") + text("p1")).second) {
            const int chunkX = (x - cellX * 4096) / kChunkSize, chunkY = (y - cellY * 4096) / kChunkSize;
            bool grass = false, density = false;
            for (const auto& entry : GrassOfChunk(world, land->second, chunkX, chunkY, {})) {
                if (entry.grass != id) continue;
                grass = true;
                bool same = true;
                for (int i = 0; i < 9; ++i) {
                    same &= std::abs(entry.density[std::size_t(i)] -
                                number(("d" + std::to_string(i)).c_str())) < 1e-4;
                }
                density |= same;
            }
            ++counts[!grass ? "chunk: grass type missing" : density ? "chunk: same" : "chunk: other density"];
            if (counts["water: checked"]++ < 3) {
                std::cout << "water " << text("water_height") << " here " << land->second.water << "\n";
            }
            counts["water: differs"] += std::abs(number("water_height") - land->second.water) > 1e-3 * std::abs(land->second.water);
        }
        file.seekg(std::streamoff(number("first")) * 16);
        for (int i = 0; i < int(number("count")); ++i) {
            float p[4];
            file.read(reinterpret_cast<char*>(p), sizeof p);
            const auto surface = SurfaceAt(world, std::floor(p[0]), std::floor(p[1]));
            if (!surface) {
                ++counts["plant: no land"];
                continue;
            }
            ++heightError[int(std::floor(p[2]) - std::floor(surface->height))];
            bool normal = true;
            for (std::size_t axis = 0; axis < 3; ++axis) {
                const double error = std::abs((p[axis] - std::floor(p[axis])) -
                    std::min(0.97, surface->normal[axis] * 0.5 + 0.5));
                worstNormal = std::max(worstNormal, error);
                normal &= error < 0.02;
            }
            ++counts[normal ? "normal: same" : "normal: differs"];
            worstLight = std::max(worstLight, double(std::abs(p[3] - surface->light)));
            ++counts[std::abs(p[3] - surface->light) < 0.01 ? "light: same" : "light: differs"];
        }
    }
    // The game puts a plant that lands on a cell not loaded yet at the bottom of
    // the world.
    for (const auto& [error, count] : heightError) {
        counts[error == 0 ? "height: same" : error < -4096 ? "height: game had no land" :
            "height: differs"] += count;
    }
    for (const auto& [name, count] : counts) std::cout << count << " " << name << "\n";
    std::cout << "worst normal error " << worstNormal << ", light " << worstLight << "\n";
} catch (const std::exception& error) {
    std::cerr << "error: " << error.what() << "\n";
    return 1;
}
