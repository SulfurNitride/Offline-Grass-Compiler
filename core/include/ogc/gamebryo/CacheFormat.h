// The grass cache file, shared by the compilers and the game plugins. Each game
// has its own magic number.
//
// One file per worldspace, little-endian:
//   Header, GrassEntry[grassCount], CellEntry[cellCount] sorted by (y, x),
//   LowestLand[cellCount] in the same order,
//   then each cell: ChunkEntry[chunkCount], Plant[] in the same order.
#pragma once

#include <cstdint>

namespace ogc::gamebryo
{
    constexpr std::uint32_t kNewVegasMagic = 0x47564E46;  // "FNVG"
    constexpr std::uint32_t kOblivionMagic = 0x474C424F;  // "OBLG"
    constexpr std::uint32_t kVersion = 3;
    constexpr int kChunkSize = 512;
    constexpr int kChunksPerSide = 8;  // of a cell

    struct Header
    {
        std::uint32_t magic, version;
        std::uint32_t worldspace;  // FormID in the load order of the build
        std::uint32_t grassCount, cellCount;
    };

    // The plugin uses the cache for a grass only if FormID and model match.
    struct GrassEntry
    {
        std::uint32_t formId;
        float positionRange, heightRange, colorRange, wavePeriod;
        std::uint8_t flags[4];  // vertex lighting, uniform scale, fit to slope, 0
        char model[104];        // lower case, backslashes, NUL-terminated
    };

    struct CellEntry
    {
        std::int16_t x, y;
        std::uint32_t offset;      // of the cell, from the start of the file
        std::uint32_t chunkCount;
        std::uint32_t plantCount;
        float baseHeight;
    };

    // The land's lowest height in each 256-unit square, row by row, rounded
    // down to 8 units: a line of sight below it is blocked for certain.
    constexpr int kSquareSize = 256;
    constexpr int kSquaresPerSide = 16;
    constexpr int kHeightStep = 8;
    using LowestLand = std::int16_t[kSquaresPerSide * kSquaresPerSide];

    struct ChunkEntry
    {
        std::uint16_t chunk;  // y * 8 + x inside the cell
        std::uint16_t grass;  // index into the grass table
        std::uint32_t firstPlant, plantCount;
    };

#pragma pack(push, 1)
    struct Plant
    {
        std::int16_t x, y;       // whole units from the chunk's corner
        std::uint16_t z;         // whole units above the cell's baseHeight
        std::uint8_t normal[3];  // (n * 0.5 + 0.5) * 255, at most 247 (0.97)
        std::uint8_t light;      // luminance * 255
    };
#pragma pack(pop)

    static_assert(sizeof(Header) == 20 && sizeof(GrassEntry) == 128);
    static_assert(sizeof(CellEntry) == 20 && sizeof(ChunkEntry) == 12);
    static_assert(sizeof(Plant) == 10);
}
