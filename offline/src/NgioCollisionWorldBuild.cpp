#include "ogc/NgioCollisionWorld.h"

#include "ogc/BaseObjectRecords.h"
#include "ogc/EnableStateGraph.h"
#include "ogc/LargeReferenceOccurrences.h"
#include "ogc/LoadOrder.h"
#include "ogc/PhysicalReferenceIndex.h"
#include "ogc/PlacedReferenceRecords.h"
#include "ogc/RecordReader.h"
#include "ogc/WorldspaceRecords.h"
#include "ogc/WinningRecordIndex.h"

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
        // Research (auditBoxes): each base's record type and OBND.
        std::map<std::pair<std::string, std::uint32_t>, const BaseObjectDefinition*> definitionOf;
        for (const auto& entry : bases.value.entries) {
            if (entry.definition && entry.definition->model && !entry.definition->model->empty()) {
                modelOf[{ Lower(entry.key.plugin), entry.key.localId }] = *entry.definition->model;
                definitionOf[{ Lower(entry.key.plugin), entry.key.localId }] = &*entry.definition;
            }
        }
        const auto keyOf = [&](WinningRecordId id) -> std::optional<std::pair<std::string, std::uint32_t>> {
            const auto view = winning.value.EntryAt(id);
            if (!view) return std::nullopt;
            return std::pair<std::string, std::uint32_t>{ Lower(view->plugin), view->localId };
        };

        // Research switches, read once.
        const char* const dumpReference = std::getenv("OGC_NGIO_DUMP_REF");
        const char* const dumpModel = std::getenv("OGC_NGIO_DUMP_MODEL");
        const char* const convention = std::getenv("OGC_NGIO_ROT");
        const char* const dumpVisual = std::getenv("OGC_VISUAL_DUMP");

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
                if (dumpReference) {
                    const auto reference = keyOf(row.reference);
                    if (reference && reference->second == std::strtoul(dumpReference, nullptr, 16)) {
                        std::fprintf(stderr,
                            "ref %s:%06X flags %08X pos %.2f %.2f %.2f rot %.4f %.4f %.4f scale %.3f xesp %d kind %d group %u\n",
                            reference->first.c_str(), reference->second, row.recordFlags,
                            row.position[0], row.position[1], row.position[2],
                            row.rotationRadians[0], row.rotationRadians[1], row.rotationRadians[2],
                            row.scale, row.hasEnableParent, static_cast<int>(row.kind),
                            row.childGroupType);
                    }
                }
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
        NgioModelExtractOptions extract;
        extract.transposeNodeRotation = options.transposeNodeRotation;
        ParallelFor(modelPaths.size(), options.threads, [&](std::size_t i) {
            const auto asset = ResolveGrassModelAsset(modelPaths[i], orderedSources);
            if (!asset) {
                states[i] = ModelState::missing;
                return;
            }
            decoded[i] = ExtractNgioModelCollision(asset.bytes, extract);
            states[i] = !decoded[i].error.empty() ? ModelState::undecoded :
                decoded[i].Empty() ? ModelState::empty : ModelState::ready;
            if (options.visualMeshes && states[i] != ModelState::ready) {
                visual[i] = ExtractNgioVisualSolids(asset.bytes);
            }
            // Research: OGC_VISUAL_DUMP=DIR writes each model without usable
            // collision as DIR/<slot>.nif (paths in DIR/models.tsv).
            if (dumpVisual && states[i] != ModelState::ready) {
                const auto path = std::string(dumpVisual) + "/" + std::to_string(i) + ".nif";
                if (FILE* out = std::fopen(path.c_str(), "wb")) {
                    std::fwrite(asset.bytes.data(), 1, asset.bytes.size(), out);
                    std::fclose(out);
                }
            }
        });
        if (dumpVisual) {
            if (FILE* out = std::fopen((std::string(dumpVisual) + "/models.tsv").c_str(), "w")) {
                for (std::size_t i = 0; i < modelPaths.size(); ++i) {
                    if (states[i] == ModelState::empty || states[i] == ModelState::undecoded) {
                        std::fprintf(out, "%zu\t%s\t%s\n", i,
                            states[i] == ModelState::empty ? "no-collision" : "undecoded",
                            modelPaths[i].c_str());
                    }
                }
                std::fclose(out);
            }
        }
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
            if (dumpModel && Lower(modelPaths[i]).find(Lower(dumpModel)) != std::string::npos) {
                for (std::size_t p = 0; p < decoded[i].pieces.size(); ++p) {
                    const auto& piece = decoded[i].pieces[p];
                    std::fprintf(stderr, "piece %s #%zu layer %u radius %.4f points %u\n",
                        modelPaths[i].c_str(), p, piece.layer, piece.radius, piece.pointCount);
                    for (std::uint32_t k = 0; k < piece.pointCount; ++k) {
                        const auto& point = decoded[i].points[piece.firstPoint + k];
                        std::fprintf(stderr, "  %.3f %.3f %.3f\n", point[0], point[1], point[2]);
                    }
                }
            }
            if (states[i] == ModelState::ready) {
                result.counters.pieces += decoded[i].pieces.size();
                worldModel[i] = result.world->AddModel(std::move(decoded[i]));
            }
        }

        std::vector<std::size_t> piecesOf(modelPaths.size());
        std::vector<std::string> unsupportedOf(modelPaths.size());
        for (std::size_t i = 0; i < modelPaths.size(); ++i) {
            if (!worldModel[i]) {
                unsupportedOf[i] = decoded[i].error;
            }
            if (worldModel[i]) {
                const auto& model = result.world->Model(*worldModel[i]);
                piecesOf[i] = model.pieces.size();
                for (const auto& [type, count] : model.unsupported) {
                    unsupportedOf[i] += type + "x" + std::to_string(count) + " ";
                }
            }
        }
        if (options.auditBoxes) {
            result.auditBoxes = std::make_unique<NgioCollisionWorld>();
        }
        std::map<std::pair<std::string, std::uint32_t>, std::optional<std::uint32_t>> boxModelOf;
        // A box from the base's OBND, as one hull piece on layer 1.
        const auto addAuditBox = [&](const Pending& item, std::string_view reason) {
            auto [slot, inserted] = boxModelOf.try_emplace(item.base);
            if (inserted) {
                const auto found = definitionOf.find(item.base);
                if (found == definitionOf.end()) return;
                const auto& bounds = found->second->bounds;
                NgioModelCollision box;
                NgioConvexPiece piece;
                piece.pointCount = 8;
                piece.layer = 1;
                for (int corner = 0; corner < 8; ++corner) {
                    std::array<float, 3> point{};
                    for (int axis = 0; axis < 3; ++axis) {
                        point[static_cast<std::size_t>(axis)] = static_cast<float>(
                            corner & (1 << axis) ? bounds.maximum[static_cast<std::size_t>(axis)] :
                                bounds.minimum[static_cast<std::size_t>(axis)]);
                    }
                    box.points.push_back(point);
                }
                for (int axis = 0; axis < 3; ++axis) {
                    const auto a = static_cast<std::size_t>(axis);
                    piece.bounds.minimum[a] = static_cast<float>(std::min(bounds.minimum[a], bounds.maximum[a]));
                    piece.bounds.maximum[a] = static_cast<float>(std::max(bounds.minimum[a], bounds.maximum[a]));
                }
                box.pieces.push_back(piece);
                slot->second = result.auditBoxes->AddModel(std::move(box));
            }
            if (!slot->second) return;
            const auto type = definitionOf.at(item.base)->type;
            std::string kind(reason);
            kind += ' ';
            for (int k = 0; k < 4; ++k) {
                kind += static_cast<char>((type >> (8 * k)) & 0xFFu);
            }
            NgioInstance instance;
            instance.model = *slot->second;
            instance.angles = item.row.rotationRadians;
            instance.toWorld.rotation = NgioReferenceRotation(item.row.rotationRadians, false);
            instance.toWorld.translation = item.row.position;
            instance.toWorld.scale = item.row.scale;
            instance.basePlugin = item.base.first;
            instance.baseLocalId = item.base.second;
            instance.cell = item.cell;
            result.auditBoxes->AddInstance(item.worldspace, std::move(instance));
            result.auditBoxKind.push_back(std::move(kind));
        };
        for (const auto& item : pending) {
            const auto slot = modelSlot.at(item.model);
            if (!result.baseModels.contains(item.base)) {
                static constexpr const char* names[] = { "ready", "missing", "undecoded", "empty" };
                result.baseModels[item.base] = {
                    modelPaths[slot],
                    names[static_cast<int>(states[slot])],
                    piecesOf[slot],
                    unsupportedOf[slot],
                };
            }
            if (!worldModel[slot]) {
                switch (states[slot]) {
                case ModelState::missing: ++result.counters.referencesMissingAsset; break;
                case ModelState::undecoded: ++result.counters.referencesUndecodedModel; break;
                default: ++result.counters.referencesWithoutCollision; break;
                }
                if (result.auditBoxes) {
                    addAuditBox(item, states[slot] == ModelState::missing ? "missing-asset" :
                        states[slot] == ModelState::undecoded ? "undecoded" : "no-collision");
                }
                continue;
            }
            // A decoded model may still carry shapes it could not decode
            // (e.g. bhkSPCollisionObject phantoms): box those references too.
            if (result.auditBoxes && !result.world->Model(*worldModel[slot]).unsupported.empty()) {
                addAuditBox(item, "partly-undecoded");
            }
            NgioInstance instance;
            instance.model = *worldModel[slot];
            instance.angles = item.row.rotationRadians;
            instance.toWorld.rotation = NgioReferenceRotation(
                item.row.rotationRadians, options.transposeReferenceRotation);
            // Research: OGC_NGIO_ROT="xyz+++" builds R_x(+x) R_y(+y) R_z(+z),
            // product in the given axis order, with a sign per axis (x, y, z).
            if (convention && std::strlen(convention) == 6) {
                std::array<std::array<float, 3>, 3> m{ { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } } };
                for (int k = 0; k < 3; ++k) {
                    const int axis = convention[k] - 'x';
                    const float sign = convention[3 + axis] == '-' ? -1.0F : 1.0F;
                    const float a = sign * item.row.rotationRadians[static_cast<std::size_t>(axis)];
                    const float c = std::cos(a);
                    const float sn = std::sin(a);
                    std::array<std::array<float, 3>, 3> r{};
                    if (axis == 0) r = { { { 1, 0, 0 }, { 0, c, -sn }, { 0, sn, c } } };
                    if (axis == 1) r = { { { c, 0, sn }, { 0, 1, 0 }, { -sn, 0, c } } };
                    if (axis == 2) r = { { { c, -sn, 0 }, { sn, c, 0 }, { 0, 0, 1 } } };
                    std::array<std::array<float, 3>, 3> product{};
                    for (int i = 0; i < 3; ++i)
                        for (int j = 0; j < 3; ++j)
                            for (int t = 0; t < 3; ++t) product[i][j] += m[i][t] * r[t][j];
                    m = product;
                }
                instance.toWorld.rotation = m;
            }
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
            instance.toWorld.rotation = NgioReferenceRotation(
                item.row.rotationRadians, options.transposeReferenceRotation);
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
