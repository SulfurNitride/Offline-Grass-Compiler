// Replays a recording of GrassOracleFO4.dll: the same input and the same draws
// must give the same bytes as the game.
//   fo4_replay grass.bin random-table.bin cosine-table.bin PLUGIN...
// The plugins are the game's, in load order; the last LAND of a form wins.
#include "ogc/fallout4/Placement.h"

#include "ogc/records/PluginScanner.h"
#include "ogc/records/RecordReader.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>

using namespace ogc;

namespace
{
    std::vector<std::byte> Read(const char* path)
    {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file) {
            std::fprintf(stderr, "cannot read %s\n", path);
            std::exit(2);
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

    struct Land
    {
        LandscapeRecord record;
        std::array<float, kLandscapeVertexCount> heights;
    };

    template <class T>
    T Get(const void* at)
    {
        T value;
        std::memcpy(&value, at, sizeof value);
        return value;
    }
}

int main(int count, char** arguments)
{
    if (count < 5) {
        std::fprintf(stderr, "usage: fo4_replay grass.bin random-table.bin cosine-table.bin PLUGIN...\n");
        return 2;
    }
    const auto recording = Read(arguments[1]);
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
    bool good = compare("random table", table, Read(arguments[2]));
    good &= compare("slope table", slopes, Read(arguments[3]));

    std::map<std::uint32_t, std::vector<std::size_t>> wanted;
    for (std::size_t at = 0; at < recording.size();) {
        const auto record = Get<Record>(&recording[at]);
        wanted[record.land].push_back(at);
        at += sizeof record + record.draws * 4u + record.words * 2u;
    }
    std::map<std::uint32_t, Land> lands;
    for (int i = 4; i < count; ++i) {
        const auto bytes = Read(arguments[i]);
        const auto scan = ScanPlugin(bytes);
        if (!scan) {
            std::fprintf(stderr, "%s: %s\n", arguments[i], scan.error.c_str());
            return 2;
        }
        for (const auto& record : scan.index.records) {
            if (record.type != Get<std::uint32_t>("LAND") || !wanted.contains(record.formId)) {
                continue;
            }
            const auto payload = ReadRecordPayload(bytes, record);
            if (!payload) {
                std::fprintf(stderr, "LAND %08X: %s\n", record.formId, payload.error.c_str());
                return 2;
            }
            auto land = DecodeLandscapeRecord(payload.bytes, record);
            if (!land) {
                std::fprintf(stderr, "LAND %08X: %s\n", record.formId, land.error.c_str());
                return 2;
            }
            const auto heights = ReconstructLandscapeHeights(land.value);
            lands[record.formId] = { std::move(land.value), heights.value };
        }
    }

    std::size_t patches = 0, exact = 0, plants = 0, samePlants = 0, noLand = 0, shown = 0;
    std::array<std::size_t, 16> wrong{};
    for (const auto& [form, places] : wanted) {
        const auto land = lands.find(form);
        if (land == lands.end()) {
            noLand += places.size();
            continue;
        }
        for (const auto at : places) {
            const auto record = Get<Record>(&recording[at]);
            const auto* draws = &recording[at + sizeof record];
            const auto* words = draws + record.draws * 4u;
            fallout4::PatchInput input;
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
            std::size_t drawn = 0;
            std::vector<std::uint16_t> output;
            fallout4::PlacePatch(input, land->second.record, land->second.heights, table, slopes, [&] {
                return drawn < record.draws ? Get<std::int32_t>(draws + 4 * drawn++) : (++drawn, 0x7FFF);
            }, output);
            ++patches;
            plants += record.words / 16;
            const bool same = drawn == record.draws && output.size() == record.words &&
                std::memcmp(output.data(), words, record.words * 2u) == 0;
            exact += same;
            if (output.size() == record.words) {
                for (std::size_t plant = 0; plant < record.words; plant += 16) {
                    bool equal = true;
                    for (std::size_t word = 0; word < 16; ++word) {
                        const bool match = Get<std::uint16_t>(words + 2 * (plant + word)) == output[plant + word];
                        wrong[word] += !match;
                        equal &= match;
                    }
                    samePlants += equal;
                }
            }
            if (!same && shown++ < 6) {
                std::printf("land %08X cell %d,%d corner %.0f,%.0f grass %08X slope fit %d: "
                            "draws %zu/%u plants %zu/%u\n", form, record.cellX, record.cellY, input.corner[0],
                    input.corner[1], record.grass, input.fitsToSlope, drawn, record.draws, output.size() / 16,
                    record.words / 16);
                for (std::size_t word = 0; word < std::min<std::size_t>(16, std::min<std::size_t>(record.words, output.size())); ++word) {
                    std::printf("  %04X/%04X", output[word], Get<std::uint16_t>(words + 2 * word));
                }
                std::printf("\n");
            }
        }
    }
    std::printf("patches %zu, exact %zu; plants %zu, exact %zu; without LAND %zu\nwrong words:", patches, exact,
        plants, samePlants, noLand);
    for (const auto value : wrong) {
        std::printf(" %zu", value);
    }
    std::printf("\n");
    return good && exact == patches && noLand == 0 ? 0 : 1;
}
