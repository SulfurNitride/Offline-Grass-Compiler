#include "ogc/grass/CompactPlacement.h"

#include <limits>

namespace ogc
{
    std::optional<CompactPlacement> CompactPlacementResult(
        const BaseLandCompileResult& result)
    {
        constexpr auto kMax = (std::numeric_limits<std::uint32_t>::max)();
        CompactPlacement out;
        out.status = result.status;
        out.error = result.error;
        out.location = result.location;
        out.counters = result.counters;
        out.encounteredGrasses = result.encounteredGrasses;
        std::size_t total = 0;
        for (const auto& batch : result.parameterBatches) {
            total += batch.packedWords.size();
        }
        if (total > kMax || result.parameterBatches.size() > kMax) {
            return std::nullopt;
        }
        out.words.reserve(total);
        out.batches.reserve(result.parameterBatches.size());
        for (const auto& batch : result.parameterBatches) {
            if (batch.anchorIndex > kMax || batch.sourceLinkOrdinal > kMax) {
                return std::nullopt;
            }
            // Cells use few grass types; a linear search keeps the order.
            std::uint32_t grass = 0;
            while (grass < out.grasses.size() && !(out.grasses[grass] == batch.grass)) {
                ++grass;
            }
            if (grass == out.grasses.size()) {
                out.grasses.push_back(batch.grass);
            }
            CompactPlacement::Batch header;
            header.anchorIndex = static_cast<std::uint32_t>(batch.anchorIndex);
            header.sourceLinkOrdinal = static_cast<std::uint32_t>(batch.sourceLinkOrdinal);
            header.wordOffset = static_cast<std::uint32_t>(out.words.size());
            header.wordCount = static_cast<std::uint32_t>(batch.packedWords.size());
            header.grass = grass;
            header.landscapePosition = batch.landscapePosition;
            header.quadrant = batch.quadrant;
            header.hasAlphaSlot = batch.alphaSlot.has_value();
            header.alphaSlot = batch.alphaSlot.value_or(0);
            out.batches.push_back(header);
            out.words.insert(out.words.end(), batch.packedWords.begin(), batch.packedWords.end());
        }
        out.grasses.shrink_to_fit();
        return out;
    }

    BaseLandCompileResult ExpandPlacement(const CompactPlacement& compact)
    {
        BaseLandCompileResult result;
        result.status = compact.status;
        result.error = compact.error;
        result.location = compact.location;
        result.counters = compact.counters;
        result.encounteredGrasses = compact.encounteredGrasses;
        result.parameterBatches.reserve(compact.batches.size());
        for (const auto& header : compact.batches) {
            BaseLandParameterBatch batch;
            batch.anchorIndex = header.anchorIndex;
            batch.quadrant = header.quadrant;
            batch.landscapePosition = header.landscapePosition;
            batch.grass = compact.grasses[header.grass];
            if (header.hasAlphaSlot) {
                batch.alphaSlot = header.alphaSlot;
            }
            batch.sourceLinkOrdinal = header.sourceLinkOrdinal;
            const auto first = compact.words.begin() + header.wordOffset;
            batch.packedWords.assign(first, first + header.wordCount);
            result.parameterBatches.push_back(std::move(batch));
        }
        return result;
    }
}
