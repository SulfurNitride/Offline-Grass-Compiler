#pragma once

// A cell's placement result held compactly between the placement and
// assembly passes: one word buffer, 24-byte batch headers and one copy of
// each grass key. ExpandPlacement rebuilds the identical result.

#include "ogc/grass/BaseLandCompiler.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace ogc
{
    struct CompactPlacement
    {
        struct Batch
        {
            std::uint32_t anchorIndex{};
            std::uint32_t sourceLinkOrdinal{};
            std::uint32_t wordOffset{};
            std::uint32_t wordCount{};
            std::uint32_t grass{};  // index into grasses
            std::uint16_t landscapePosition{};
            std::uint8_t quadrant{};
            std::uint8_t alphaSlot{};  // valid when hasAlphaSlot
            bool hasAlphaSlot{};
        };

        BaseLandCompileStatus status{ BaseLandCompileStatus::invalidInput };
        std::string error;
        BaseLandCompileLocation location;
        BaseLandCompileCounters counters;
        std::vector<BaseLandEncounteredGrass> encounteredGrasses;
        std::vector<FormKey> grasses;
        std::vector<Batch> batches;
        std::vector<std::uint16_t> words;
    };

    // Empty when a field does not fit the compact form; the caller then
    // keeps the full result.
    [[nodiscard]] std::optional<CompactPlacement> CompactPlacementResult(
        const BaseLandCompileResult& result);

    [[nodiscard]] BaseLandCompileResult ExpandPlacement(
        const CompactPlacement& compact);
}
