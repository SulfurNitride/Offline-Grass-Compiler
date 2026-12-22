#include "ogc/grass/CompactPlacement.h"

#include <cstdio>
#include <cstdlib>

namespace
{
    int failures = 0;
    void Check(bool ok, const char* what)
    {
        if (!ok) {
            std::fprintf(stderr, "FAILED: %s\n", what);
            ++failures;
        }
    }
}

int main()
{
    ogc::BaseLandCompileResult result;
    result.status = ogc::BaseLandCompileStatus::ready;
    result.counters.acceptedInstances = 3;
    const ogc::FormKey a{ "A Long Plugin Name For Heap.esp", 0x800 };
    const ogc::FormKey b{ "Skyrim.esm", 0x1234 };
    const auto add = [&](std::size_t anchor, std::uint8_t quadrant, std::uint16_t position,
                         const ogc::FormKey& grass, std::optional<std::uint8_t> alpha,
                         std::size_t link, std::vector<std::uint16_t> words) {
        ogc::BaseLandParameterBatch batch;
        batch.anchorIndex = anchor;
        batch.quadrant = quadrant;
        batch.landscapePosition = position;
        batch.grass = grass;
        batch.alphaSlot = alpha;
        batch.sourceLinkOrdinal = link;
        batch.packedWords = std::move(words);
        result.parameterBatches.push_back(std::move(batch));
    };
    add(0, 1, 17, a, std::nullopt, 0, { 1, 2, 3 });
    add(5, 3, 289, b, std::uint8_t{ 0 }, 2, {});
    add(7, 0, 0, a, std::uint8_t{ 255 }, 1, { 9, 8 });

    const auto compact = ogc::CompactPlacementResult(result);
    Check(compact.has_value(), "compacts");
    Check(compact->grasses.size() == 2, "each grass key stored once");
    Check(compact->words.size() == 5, "one word buffer");
    const auto expanded = ogc::ExpandPlacement(*compact);
    Check(expanded.status == result.status, "status round-trips");
    Check(expanded.counters.acceptedInstances == 3, "counters round-trip");
    Check(expanded.parameterBatches.size() == result.parameterBatches.size(), "batch count");
    for (std::size_t i = 0; i < result.parameterBatches.size(); ++i) {
        const auto& l = result.parameterBatches[i];
        const auto& r = expanded.parameterBatches[i];
        Check(l.anchorIndex == r.anchorIndex && l.quadrant == r.quadrant &&
                l.landscapePosition == r.landscapePosition && l.grass == r.grass &&
                l.alphaSlot == r.alphaSlot && l.sourceLinkOrdinal == r.sourceLinkOrdinal &&
                l.packedWords == r.packedWords,
            "batch round-trips exactly");
    }
    if (failures == 0) {
        std::puts("compact placement tests passed");
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
