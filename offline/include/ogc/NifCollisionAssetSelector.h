#pragma once

#include "ogc/BaseObjectRecords.h"
#include "ogc/NifCollisionAssetCatalog.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    struct NifCollisionAssetSelectionLimits
    {
        std::size_t maximumInventoryEntries{ 1024u * 1024u };
        std::size_t maximumRequests{ 1024u * 1024u };
        std::size_t maximumModelPathBytes{ 4096u };
        std::size_t maximumTotalModelPathBytes{ 64u * 1024u * 1024u };
    };

    struct NifCollisionAssetSelectionCounters
    {
        std::size_t inventoryEntries{};
        std::size_t decodedModels{};
        std::size_t selectedRequests{};
        std::size_t skippedEntries{};
        std::size_t modelPathBytes{};
    };

    enum class NifCollisionAssetSelectionStatus : std::uint8_t
    {
        ready,
        invalidInput,
        resourceLimit,
        allocationFailure,
    };

    struct NifCollisionAssetSelectionResult
    {
        NifCollisionAssetSelectionStatus status{
            NifCollisionAssetSelectionStatus::invalidInput };
        std::vector<NifCollisionAssetRequest> requests;
        NifCollisionAssetSelectionCounters counters;
        std::size_t entryIndex{};
        FormKey base;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NifCollisionAssetSelectionStatus::ready;
        }
    };

    // Converts a first-reference-ordered winning base inventory into catalog
    // requests. Every entry must have a positive referenceCount and strictly
    // increasing firstReferenceEntry values. Only a decoded generic model
    // with a complete, source-agreeing live winning record is selected;
    // malformed decoded entries fail closed. This boundary does not
    // canonicalize paths, read assets, discover load order, or infer collision
    // membership.
    [[nodiscard]] NifCollisionAssetSelectionResult
        BuildNifCollisionAssetRequests(
            std::span<const BaseObjectInventoryEntry> inventory,
            const WinningRecordIndex& winningIndex,
            const NifCollisionAssetSelectionLimits& limits = {});
}
