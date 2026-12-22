#include "ogc/collision/NgioCollisionWorld.h"

#include "ogc/records/BaseObjectRecords.h"
#include "ogc/records/EnableStateGraph.h"
#include "ogc/records/LargeReferenceOccurrences.h"
#include "ogc/records/LoadOrder.h"
#include "ogc/records/PhysicalReferenceIndex.h"
#include "ogc/records/PlacedReferenceRecords.h"
#include "ogc/records/RecordReader.h"
#include "ogc/records/WorldspaceRecords.h"
#include "ogc/records/WinningRecordIndex.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <atomic>
#include <cctype>
#include <cmath>
#include <thread>
#include <unordered_set>
#include <utility>

namespace ogc
{
    namespace
    {
        [[nodiscard]] std::string Lower(std::string_view text)
        {
            std::string result(text);
            for (auto& c : result) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            return result;
        }

        template <typename Body>
        void ParallelFor(std::size_t count, std::size_t threads, Body&& body)
        {
            if (threads == 0) {
                threads = std::max(1u, std::thread::hardware_concurrency());
            }
            threads = std::max<std::size_t>(1, std::min(threads, count));
            std::atomic<std::size_t> next{ 0 };
            std::vector<std::thread> workers;
            for (std::size_t t = 1; t < threads; ++t) {
                workers.emplace_back([&] {
                    for (auto i = next++; i < count; i = next++) body(i);
                });
            }
            for (auto i = next++; i < count; i = next++) body(i);
            for (auto& worker : workers) worker.join();
        }
    }

    NgioWorldBuildResult BuildNgioCollisionWorld(
        std::span<const ScannedPluginSnapshot* const> plugins,
        std::span<const AssetSourcePtr> orderedSources,
        const NgioWorldBuildOptions& options)
    {
        NgioWorldBuildResult result;
        auto fail = [&](std::string error) {
            result.error = std::move(error);
            result.world.reset();
            return std::move(result);
        };
        std::vector<std::span<const std::byte>> views;
        std::vector<PluginIndex> indexes;
        std::vector<PluginHeader> headers;
        for (const auto* plugin : plugins) {
            views.push_back(plugin->Bytes());
            indexes.push_back(plugin->Index());
            headers.push_back(plugin->Header());
        }
        const auto resolver = FormIdResolver::Create(headers);
        if (!resolver) return fail("resolver: " + resolver.error);
        const auto winners = ResolveWinningRecords(headers, indexes);
        if (!winners) return fail("winners: " + winners.error);
        const auto winning = WinningRecordIndex::Create(winners.value, indexes, resolver.value);
        if (!winning) return fail("winning index: " + winning.error);
        const auto references = BuildWinningPlacedReferenceInventory(
            views, indexes, resolver.value, winning.value);
        if (!references) return fail("references: " + references.error);
        const auto bases = BuildWinningBaseObjectInventory(
            views, indexes, winning.value, references.value);
        if (!bases) return fail("base objects: " + bases.error);
        const auto enable = EnableStateAuthoringGraph::Create(references.value, winning.value);
        if (!enable) return fail("enable state: " + enable.error);
        const auto physical = PhysicalReferenceIndex::Create(
            views, indexes, resolver.value, winning.value, references.value, &enable.value);
        if (!physical) return fail("physical index: " + physical.error);

        // Large references: every plugin's WRLD RNAM is accumulated, and an
        // entry counts when its outer grid cell is the reference's own cell
        // (F-074: BGSLargeRefData's filtered map).
        std::unordered_set<std::uint32_t> largeReferences;
        {
            constexpr std::uint32_t kWorldspaceType = 0x444C5257u;
            std::vector<WorldspaceLargeReferenceDefinition> definitions;
            for (std::size_t p = 0; p < indexes.size(); ++p) {
                for (std::size_t r = 0; r < indexes[p].records.size(); ++r) {
                    const auto& record = indexes[p].records[r];
                    if (record.type != kWorldspaceType) continue;
                    const auto payload = ReadRecordPayload(views[p], record);
                    if (!payload) return fail("WRLD payload: " + payload.error);
                    auto definition = DecodeWorldspaceLargeReferenceDefinition(
                        payload.bytes, record, p, r);
                    if (!definition) return fail("WRLD RNAM: " + definition.error);
                    definitions.push_back(std::move(definition.value));
                }
            }
            const auto occurrences = LargeReferenceOccurrenceIndex::Create(
                definitions, resolver.value, winning.value);
            if (!occurrences) return fail("large references: " + occurrences.error);
            for (const auto& row : occurrences.value.Occurrences()) {
                const auto id = row.reference.WinningRecord();
                if (id && !row.FilteredOutCandidate()) {
                    largeReferences.insert(id->value);
                }
            }
            result.counters.largeReferences = largeReferences.size();
        }

        // Authored enable state: a reference with an enable parent follows
        // the parent (inverted by the Opposite flag) and ignores its own
        // flag; one without a parent uses its initially-disabled flag.
        // External, missing and cyclic parents count as enabled
        // (Hypothesis; NGIO precaches before any quest script runs).
        const auto nodes = enable.value.Nodes();
        std::map<std::pair<std::string, std::uint32_t>, std::size_t> nodeOf;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            nodeOf.emplace(std::pair{ Lower(nodes[i].key.plugin), nodes[i].key.localId }, i);
        }
        std::vector<std::int8_t> enabledMemo(nodes.size(), -1);
        const auto enabledAt = [&](std::size_t start) {
            std::vector<std::size_t> chain;
            std::size_t current = start;
            bool state = true;
            for (std::size_t hop = 0;; ++hop) {
                if (enabledMemo[current] >= 0) {
                    state = enabledMemo[current] != 0;
                    break;
                }
                chain.push_back(current);
                const auto& node = nodes[current];
                if (!node.parent) {
                    state = !node.initiallyDisabled;
                    break;
                }
                if (!node.parent->graphParentNodeIndex || hop > nodes.size()) {
                    state = true;
                    break;
                }
                current = *node.parent->graphParentNodeIndex;
            }
            // Unwind: each link applies its own Opposite flag.
            for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
                const auto& node = nodes[*it];
                if (node.parent && node.parent->graphParentNodeIndex) {
                    state = state != node.parent->oppositeOfParent;
                } else if (node.parent) {
                    state = !node.parent->oppositeOfParent;
                } else {
                    state = !node.initiallyDisabled;
                }
                enabledMemo[*it] = state ? 1 : 0;
            }
            return enabledMemo[start] != 0;
        };

        std::map<std::pair<std::string, std::uint32_t>, std::string> modelOf;
        for (const auto& entry : bases.value.entries) {
            if (entry.definition && entry.definition->model && !entry.definition->model->empty()) {
                modelOf[{ Lower(entry.key.plugin), entry.key.localId }] = *entry.definition->model;
            }
        }
        const auto keyOf = [&](WinningRecordId id) -> std::optional<std::pair<std::string, std::uint32_t>> {
            const auto view = winning.value.EntryAt(id);
            if (!view) return std::nullopt;
            return std::pair<std::string, std::uint32_t>{ Lower(view->plugin), view->localId };
        };

        // Pass 1: the models in use.
        struct Pending
        {
            std::uint32_t worldspace;
            std::string model;
            std::pair<std::string, std::uint32_t> base;
            PhysicalReferenceRow row;
            std::array<std::int32_t, 2> cell;
        };
        std::vector<Pending> pending;
        std::map<std::string, std::size_t> modelSlot;
        std::vector<std::string> modelPaths;
        const auto& physicalIndex = physical.value;
        for (std::size_t c = 0; c < physicalIndex.CellCount(); ++c) {
            const auto bucket = physicalIndex.CellAt(c);
            if (!bucket || !bucket->worldspace) continue;
            const auto world = keyOf(*bucket->worldspace);
            if (!world) continue;
            ++result.counters.cells;
            const auto [worldEntry, inserted] = result.worldspaces.emplace(
                *world, static_cast<std::uint32_t>(result.worldspaces.size()));
            (void)inserted;
            for (const auto& row : bucket->directReferences) {
                ++result.counters.references;
                bool enabled = !row.initiallyDisabled;
                if (const auto reference = keyOf(row.reference)) {
                    const auto node = nodeOf.find(*reference);
                    if (node != nodeOf.end()) {
                        enabled = enabledAt(node->second);
                    }
                }
                if (!enabled) {
                    ++result.counters.disabledReferences;
                    continue;
                }
                const auto base = keyOf(row.base);
                const auto model = base ? modelOf.find(*base) : modelOf.end();
                if (model == modelOf.end()) {
                    ++result.counters.referencesWithoutModel;
                    continue;
                }
                const auto lowered = Lower(model->second);
                if (!modelSlot.contains(lowered)) {
                    modelSlot.emplace(lowered, modelPaths.size());
                    modelPaths.push_back(model->second);
                }
                std::array<std::int32_t, 2> cell{
                    static_cast<std::int32_t>(std::floor(row.position[0] / 4096.0F)),
                    static_cast<std::int32_t>(std::floor(row.position[1] / 4096.0F)),
                };
                if (bucket->coordinates) cell = *bucket->coordinates;
                pending.push_back({ worldEntry->second, lowered, *base, row, cell });
            }
        }

        // Pass 2: decode the models in parallel.
        enum class ModelState : std::uint8_t { ready, missing, undecoded, empty };
        std::vector<NgioModelCollision> decoded(modelPaths.size());
        std::vector<NgioVisualExtract> visual(options.visualMeshes ? modelPaths.size() : 0u);
        std::vector<ModelState> states(modelPaths.size(), ModelState::missing);
        ParallelFor(modelPaths.size(), options.threads, [&](std::size_t i) {
            const auto asset = ResolveGrassModelAsset(modelPaths[i], orderedSources);
            if (!asset) {
                states[i] = ModelState::missing;
                return;
            }
            decoded[i] = ExtractNgioModelCollision(asset.bytes);
            states[i] = !decoded[i].error.empty() ? ModelState::undecoded :
                decoded[i].Empty() ? ModelState::empty : ModelState::ready;
            if (options.visualMeshes && states[i] != ModelState::ready) {
                visual[i] = ExtractNgioVisualSolids(asset.bytes);
            }
        });
        result.world = std::make_unique<NgioCollisionWorld>();
        std::vector<std::optional<std::uint32_t>> worldModel(modelPaths.size());
        for (std::size_t i = 0; i < modelPaths.size(); ++i) {
            ++result.counters.models;
            switch (states[i]) {
            case ModelState::missing: ++result.counters.modelsMissing; break;
            case ModelState::undecoded: {
                ++result.counters.modelsUndecoded;
                ++result.modelErrors[decoded[i].error.substr(0, 60)];
                break;
            }
            case ModelState::empty: ++result.counters.modelsWithoutCollision; break;
            case ModelState::ready: break;
            }
            for (const auto& [type, count] : decoded[i].unsupported) {
                result.unsupported[type] += count;
            }
            if (states[i] == ModelState::ready) {
                result.counters.pieces += decoded[i].pieces.size();
                worldModel[i] = result.world->AddModel(std::move(decoded[i]));
            }
        }

        for (const auto& item : pending) {
            const auto slot = modelSlot.at(item.model);
            result.baseModels.try_emplace(item.base, modelPaths[slot]);
            if (!worldModel[slot]) {
                switch (states[slot]) {
                case ModelState::missing: ++result.counters.referencesMissingAsset; break;
                case ModelState::undecoded: ++result.counters.referencesUndecodedModel; break;
                default: ++result.counters.referencesWithoutCollision; break;
                }
                continue;
            }
            NgioInstance instance;
            instance.model = *worldModel[slot];
            instance.angles = item.row.rotationRadians;
            instance.toWorld.rotation = NgioReferenceRotation(item.row.rotationRadians);
            instance.toWorld.translation = item.row.position;
            instance.toWorld.scale = item.row.scale;
            instance.basePlugin = item.base.first;
            instance.baseLocalId = item.base.second;
            instance.cell = item.cell;
            if (const auto reference = keyOf(item.row.reference)) {
                instance.referencePlugin = reference->first;
                instance.referenceLocalId = reference->second;
            }
            instance.hasEnableParent = item.row.hasEnableParent;
            instance.persistent = item.row.childGroupType == 8u;
            instance.large = largeReferences.contains(item.row.reference.value);
            result.world->AddInstance(item.worldspace, std::move(instance));
            ++result.counters.instances;
        }

        // Visual meshes, after every collision instance.
        std::vector<std::optional<std::uint32_t>> visualModel(visual.size());
        for (std::size_t i = 0; i < visual.size(); ++i) {
            for (const auto& shape : visual[i].shapes) {
                ++result.visualShapes[shape.skipped.empty() ? "solid" : shape.skipped];
            }
            for (const auto& [type, count] : visual[i].model.unsupported) {
                result.visualShapes["not-read " + type] += count;
            }
            if (!visual[i].model.error.empty()) {
                ++result.visualShapes["model-error"];
            }
            if (!visual[i].model.pieces.empty()) {
                ++result.counters.visualModels;
                result.counters.visualTriangles += visual[i].model.pieces.size();
                visualModel[i] = result.world->AddModel(std::move(visual[i].model));
            }
        }
        for (const auto& item : pending) {
            const auto slot = modelSlot.at(item.model);
            if (worldModel[slot] || slot >= visualModel.size() || !visualModel[slot]) {
                continue;
            }
            NgioInstance instance;
            instance.model = *visualModel[slot];
            instance.angles = item.row.rotationRadians;
            instance.toWorld.rotation = NgioReferenceRotation(item.row.rotationRadians);
            instance.toWorld.translation = item.row.position;
            instance.toWorld.scale = item.row.scale;
            instance.basePlugin = item.base.first;
            instance.baseLocalId = item.base.second;
            instance.cell = item.cell;
            if (const auto reference = keyOf(item.row.reference)) {
                instance.referencePlugin = reference->first;
                instance.referenceLocalId = reference->second;
            }
            instance.hasEnableParent = item.row.hasEnableParent;
            instance.persistent = item.row.childGroupType == 8u;
            instance.large = largeReferences.contains(item.row.reference.value);
            result.world->AddInstance(item.worldspace, std::move(instance));
            ++result.counters.visualInstances;
        }
        return result;
    }
}
