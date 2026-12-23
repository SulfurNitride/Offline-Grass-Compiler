// Checks our grass against a recording of GrassOracleFO4.dll:
//   fo4_replay FOLDER WORLDSPACE GRASSES_PER_TEXTURE PLUGIN...
// 1. What the game passed to its placement function, call by call, is what we
//    get from the plugins.
// 2. The same input and the same draws give the same bytes.
// The plugins are the game's, in load order; the number is its iMaxGrassTypesPerTexure.
#include "ogc/fallout4/Cell.h"
#include "ogc/fallout4/Fallout4.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <stdexcept>

using namespace ogc;

namespace
{
    std::vector<std::byte> Read(const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file) {
            throw std::runtime_error("cannot read " + path.string());
        }
        std::vector<std::byte> bytes(static_cast<std::size_t>(file.tellg()));
        file.seekg(0);
        file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        return bytes;
    }

    struct Record  // as in fallout4/oracle/src/Plugin.cpp
    {
        char magic[4];
        std::uint32_t world, land, thread;
        std::int32_t cellX, cellY;
        std::uint32_t quadrant;
        float corner[2];
        std::uint32_t water[6];
        std::uint8_t parameter[0x50];
        std::uint32_t grass, draws, words;
    };

    template <class T>
    T Get(const void* at)
    {
        T value;
        std::memcpy(&value, at, sizeof value);
        return value;
    }

    // The input's fields in one fixed order, by name.
    std::vector<std::pair<const char*, std::uint32_t>> Fields(const fallout4::CellPatch& patch)
    {
        const auto& input = patch.input;
        const auto bits = [](float value) { return Get<std::uint32_t>(&value); };
        std::vector<std::pair<const char*, std::uint32_t>> fields{
            { "grass", patch.grass }, { "quadrant", patch.quadrant }, { "corner x", bits(input.corner[0]) },
            { "corner y", bits(input.corner[1]) }, { "table", input.counter },
            { "position range", bits(input.positionRange) }, { "height range", bits(input.heightRange) },
            { "colour range", bits(input.colorRange) }, { "fits to slope", input.fitsToSlope },
            { "water distance", bits(input.waterDistance) }, { "water state", input.waterState },
            { "water level", bits(input.waterLevel) }, { "least slope", input.minimumSlope },
            { "most slope", input.maximumSlope } };
        for (const float value : input.density) {
            fields.emplace_back("density", bits(value));
        }
        return fields;
    }
}

int main(int count, char** arguments)
try {
    if (count < 5) {
        std::fprintf(stderr, "usage: fo4_replay FOLDER WORLDSPACE GRASSES_PER_TEXTURE PLUGIN...\n");
        return 2;
    }
    const std::filesystem::path folder(arguments[1]);
    fallout4::Settings settings;
    settings.grassesPerTexture = std::stoi(arguments[3]);
    const auto recording = Read(folder / "grass.bin");
    const auto table = fallout4::BuildRandomTable();
    const auto slopes = BuildGrassSlopeTable();
    const auto compare = [](const char* name, const auto& ours, const std::vector<std::byte>& game) {
        std::size_t different = 0;
        for (std::size_t i = 0; i < ours.size(); ++i) {
            different += Get<std::uint32_t>(&game[i * 4]) != Get<std::uint32_t>(&ours[i]);
        }
        std::printf("%s: %zu of %zu entries differ\n", name, different, ours.size());
        return different == 0;
    };
    bool good = compare("random table", table, Read(folder / "random-table.bin"));
    good &= compare("slope table", slopes, Read(folder / "cosine-table.bin"));

    const auto world = gamebryo::LoadWorld(fallout4::Fallout4(), { arguments + 4, arguments + count }, arguments[2],
        [](const std::string& plugin, const std::string& what, const std::string& why) {
            std::printf("skipped [%s] %s: %s\n", plugin.c_str(), what.c_str(), why.c_str());
        });

    std::size_t patches = 0, exact = 0, plants = 0, samePlants = 0, other = 0, shown = 0;
    // The calls of a cell come in a row on one thread; a cell can be made again.
    std::map<std::uint32_t, std::vector<std::size_t>> byThread;
    for (std::size_t at = 0; at < recording.size();) {
        const auto record = Get<Record>(&recording[at]);
        if (record.world == world.formId) {
            byThread[record.thread].push_back(at);
        } else {
            ++other;
        }
        at += sizeof record + record.draws * 4u + record.words * 2u;
    }
    std::size_t visits = 0, wrongLength = 0, inputs = 0, sameInputs = 0;
    std::set<gamebryo::CellCoordinates> cells;
    std::map<std::string, std::size_t> wrongFields;
    for (const auto& [thread, places] : byThread) {
        std::vector<fallout4::CellPatch> ours;
        std::size_t next = 0;
        std::uint32_t land = 0;
        for (const auto at : places) {
            const auto record = Get<Record>(&recording[at]);
            const gamebryo::CellCoordinates cell{ record.cellY, record.cellX };
            if (record.land != land || next == ours.size()) {
                wrongLength += next != ours.size();
                land = record.land;
                next = 0;
                ours = fallout4::PatchesOfCell(world, cell, settings);
                ++visits;
                cells.insert(cell);
            }
            fallout4::CellPatch game{ record.grass, static_cast<std::uint8_t>(record.quadrant), {} };
            auto& input = game.input;
            input.cell = { record.cellX, record.cellY };
            input.corner = { record.corner[0], record.corner[1] };
            input.positionRange = Get<float>(record.parameter + 0x0C);
            input.heightRange = Get<float>(record.parameter + 0x10);
            input.colorRange = Get<float>(record.parameter + 0x14);
            input.fitsToSlope = record.parameter[0x22] != 0;
            input.density = Get<GrassDensityGrid>(record.parameter + 0x28);
            input.waterDistance = Get<float>(&record.water[0]);
            input.waterState = record.water[1];
            input.waterLevel = Get<float>(&record.water[2]);
            input.minimumSlope = record.water[3];
            input.maximumSlope = record.water[4];
            input.counter = record.water[5];
            ++inputs;
            if (next < ours.size()) {
                const auto a = Fields(ours[next]), b = Fields(game);
                sameInputs += a == b;
                for (std::size_t i = 0; i < a.size(); ++i) {
                    if (a[i] != b[i]) {
                        ++wrongFields[a[i].first];
                        if (shown++ < 8) {
                            std::printf("cell %d,%d call %zu grass %08X: %s %08X, the game %08X\n", record.cellX,
                                record.cellY, next, record.grass, a[i].first, a[i].second, b[i].second);
                        }
                    }
                }
                ++next;
            }

            const auto* draws = &recording[at + sizeof record];
            const auto* words = draws + record.draws * 4u;
            const auto& ground = world.lands.at(cell);
            std::size_t drawn = 0;
            std::vector<std::uint16_t> output;
            fallout4::PlacePatch(input, *ground.record, ground.heights, table, slopes, [&] {
                return drawn < record.draws ? Get<std::int32_t>(draws + 4 * drawn++) : (++drawn, 0x7FFF);
            }, output);
            ++patches;
            plants += record.words / 16;
            exact += drawn == record.draws && output.size() == record.words &&
                std::memcmp(output.data(), words, record.words * 2u) == 0;
            if (output.size() == record.words) {
                for (std::size_t plant = 0; plant < record.words; plant += 16) {
                    samePlants += std::memcmp(output.data() + plant, words + 2 * plant, 32) == 0;
                }
            }
        }
        wrongLength += next != ours.size();
    }
    std::printf("input: %zu cells, %zu visits, %zu with a wrong number of calls; calls %zu, exact %zu\n", cells.size(),
        visits, wrongLength, inputs, sameInputs);
    for (const auto& [name, number] : wrongFields) {
        std::printf("  wrong %s: %zu\n", name.c_str(), number);
    }
    std::printf("output: calls %zu, exact %zu; plants %zu, exact %zu; calls in other worldspaces %zu\n", patches,
        exact, plants, samePlants, other);
    return good && exact == patches && sameInputs == inputs && wrongLength == 0 && patches != 0 ? 0 : 1;
} catch (const std::exception& error) {
    std::fprintf(stderr, "error: %s\n", error.what());
    return 2;
}
