#include "ogc/NifCollisionAssetSelector.h"

#include <algorithm>
#include <functional>
#include <limits>
#include <new>
#include <optional>
#include <unordered_set>
#include <utility>

namespace ogc
{
    namespace
    {
        struct FormKeyHash
        {
            [[nodiscard]] std::size_t operator()(
                const FormKey& key) const noexcept
            {
                const auto pluginHash = std::hash<std::string>{}(key.plugin);
                const auto idHash = std::hash<std::uint32_t>{}(key.localId);
                return pluginHash ^ (idHash + static_cast<std::size_t>(
                    0x9e3779b9u) + (pluginHash << 6u) + (pluginHash >> 2u));
            }
        };
    }

    NifCollisionAssetSelectionResult BuildNifCollisionAssetRequests(
        std::span<const BaseObjectInventoryEntry> inventory,
        const WinningRecordIndex& winningIndex,
        const NifCollisionAssetSelectionLimits& limits)
    {
        NifCollisionAssetSelectionResult result{};
        result.status = NifCollisionAssetSelectionStatus::ready;
        result.counters.inventoryEntries = inventory.size();

        if (inventory.size() > limits.maximumInventoryEntries) {
            result.status = NifCollisionAssetSelectionStatus::resourceLimit;
            result.error = "base-object inventory exceeds selector limit";
            return result;
        }
        try {
            std::unordered_set<FormKey, FormKeyHash> seenBases;
            seenBases.reserve(inventory.size());
            result.requests.reserve(std::min(
                inventory.size(), limits.maximumRequests));
            std::optional<std::size_t> previousFirstReferenceEntry;
            for (std::size_t entryIndex = 0u;
                 entryIndex < inventory.size();
                 ++entryIndex) {
                const auto& entry = inventory[entryIndex];
                if (entry.referenceCount == 0u) {
                    result.status =
                        NifCollisionAssetSelectionStatus::invalidInput;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error =
                        "base-object inventory entry has no references";
                    result.requests.clear();
                    return result;
                }
                if (previousFirstReferenceEntry &&
                    entry.firstReferenceEntry <=
                        *previousFirstReferenceEntry) {
                    result.status =
                        NifCollisionAssetSelectionStatus::invalidInput;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error =
                        "base-object inventory first-reference entries are not strictly increasing";
                    result.requests.clear();
                    return result;
                }
                previousFirstReferenceEntry = entry.firstReferenceEntry;
                if (!seenBases.emplace(entry.key).second) {
                    result.status =
                        NifCollisionAssetSelectionStatus::invalidInput;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error =
                        "base-object inventory contains a duplicate winning base";
                    result.requests.clear();
                    return result;
                }
                if (entry.status != BaseObjectRecordStatus::decodedModel) {
                    ++result.counters.skippedEntries;
                    continue;
                }
                ++result.counters.decodedModels;
                if (!entry.definition || !entry.definition->model ||
                    entry.definition->model->empty()) {
                    result.status =
                        NifCollisionAssetSelectionStatus::invalidInput;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error =
                        "decoded model inventory entry lacks a non-empty model";
                    result.requests.clear();
                    return result;
                }
                if (entry.definition->modelSchema !=
                    BaseObjectModelSchema::genericModel) {
                    result.status =
                        NifCollisionAssetSelectionStatus::invalidInput;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error =
                        "decoded model inventory entry has a non-generic schema";
                    result.requests.clear();
                    return result;
                }
                const auto& model = *entry.definition->model;
                if (model.size() > limits.maximumModelPathBytes) {
                    result.status =
                        NifCollisionAssetSelectionStatus::resourceLimit;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error = "base-object model path exceeds selector limit";
                    result.requests.clear();
                    return result;
                }
                if (result.counters.modelPathBytes >
                    std::numeric_limits<std::size_t>::max() - model.size()) {
                    result.status =
                        NifCollisionAssetSelectionStatus::resourceLimit;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error = "selector model-path byte count overflows";
                    result.requests.clear();
                    return result;
                }
                if (result.counters.modelPathBytes + model.size() >
                    limits.maximumTotalModelPathBytes) {
                    result.status =
                        NifCollisionAssetSelectionStatus::resourceLimit;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error =
                        "selector aggregate model-path bytes exceed limit";
                    result.requests.clear();
                    return result;
                }
                if (result.requests.size() >= limits.maximumRequests) {
                    result.status =
                        NifCollisionAssetSelectionStatus::resourceLimit;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error = "selector request count exceeds limit";
                    result.requests.clear();
                    return result;
                }
                const auto winner = winningIndex.Lookup(entry.key);
                if (winner.status != WinningRecordLookupStatus::live ||
                    !winner.record) {
                    result.status =
                        NifCollisionAssetSelectionStatus::invalidInput;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error =
                        "decoded base model does not have a live winning record";
                    result.requests.clear();
                    return result;
                }
                if (!entry.pluginIndex || !entry.recordIndex || !entry.type) {
                    result.status =
                        NifCollisionAssetSelectionStatus::invalidInput;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error =
                        "decoded model inventory entry lacks complete winning provenance";
                    result.requests.clear();
                    return result;
                }
                if (*entry.pluginIndex != winner.record->pluginIndex) {
                    result.status =
                        NifCollisionAssetSelectionStatus::invalidInput;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error =
                        "base inventory disagrees with winning plugin provenance";
                    result.requests.clear();
                    return result;
                }
                if (*entry.recordIndex != winner.record->recordIndex) {
                    result.status =
                        NifCollisionAssetSelectionStatus::invalidInput;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error =
                        "base inventory disagrees with winning record provenance";
                    result.requests.clear();
                    return result;
                }
                if (*entry.type != winner.record->type) {
                    result.status =
                        NifCollisionAssetSelectionStatus::invalidInput;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error =
                        "base inventory disagrees with winning record type";
                    result.requests.clear();
                    return result;
                }
                if (entry.definition->type != winner.record->type) {
                    result.status =
                        NifCollisionAssetSelectionStatus::invalidInput;
                    result.entryIndex = entryIndex;
                    result.base = entry.key;
                    result.error =
                        "decoded base definition disagrees with winning record type";
                    result.requests.clear();
                    return result;
                }
                result.requests.push_back(NifCollisionAssetRequest{
                    winner.record->id, model });
                ++result.counters.selectedRequests;
                result.counters.modelPathBytes += model.size();
            }
        } catch (const std::bad_alloc&) {
            result.status = NifCollisionAssetSelectionStatus::allocationFailure;
            result.requests.clear();
            result.error = "selector allocation failed";
        }
        return result;
    }
}
