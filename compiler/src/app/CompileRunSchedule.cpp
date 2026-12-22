#include "CompileRun.h"

#include "Events.h"
#include "ParallelFor.h"

#include "ogc/grass/LandscapeSurface.h"

#include <algorithm>
#include <ranges>
#include <span>
#include <tuple>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kRecordPersistentFlag = 0x400u;

        std::string RecordProvenanceFields(
            std::span<const PluginInput> inputs,
            std::size_t pluginIndex,
            std::size_t recordIndex)
        {
            const auto& input = inputs[pluginIndex];
            // Scanner record indices are zero-based and include TES4. Its
            // validated payload offsets follow the 24-byte record headers.
            const auto& record = input.snapshot.Index().records[recordIndex];
            return "\"raw_form_id\":" + std::to_string(record.formId) +
                ",\"source_plugin\":" +
                JsonString(NormalizePluginName(input.snapshot.Header().name)) +
                ",\"source_plugin_index\":" + std::to_string(pluginIndex) +
                ",\"record_index\":" + std::to_string(recordIndex) +
                ",\"record_header_offset\":" +
                std::to_string(record.dataOffset - 24u) +
                ",\"payload_offset\":" + std::to_string(record.dataOffset) +
                ",\"payload_size\":" + std::to_string(record.dataSize) +
                ",\"header_flags\":" + std::to_string(record.flags);
        }

        void EmitLandSupplierConflicts(
            std::span<const CellJob> jobs,
            std::span<const PluginInput> inputs,
            const std::map<Key, CellDefinition>& cellDefinitions)
        {
            std::map<std::pair<Key, Key>, std::vector<const CellJob*>> groups;
            for (const auto& job : jobs) {
                groups[{ MakeKey(job.worldspace), MakeKey(job.cell) }].push_back(&job);
            }
            for (auto& [identity, candidates] : groups) {
                if (candidates.size() < 2u ||
                    std::ranges::all_of(candidates, [&](const CellJob* candidate) {
                        return candidate->landscape == candidates.front()->landscape;
                    })) {
                    continue;
                }
                const auto cell = cellDefinitions.find(identity.second);
                if (cell == cellDefinitions.end()) {
                    continue;
                }
                // Serialized source order is evidence for a future native load
                // trace. It neither chooses a supplier nor changes job order.
                std::ranges::sort(candidates, [](const CellJob* left,
                                                 const CellJob* right) {
                    return std::tie(
                               left->winningPluginIndex, left->winningRecordIndex) <
                        std::tie(right->winningPluginIndex, right->winningRecordIndex);
                });
                std::string candidateJson = "[";
                for (std::size_t index = 0; index < candidates.size(); ++index) {
                    if (index != 0u) {
                        candidateJson += ',';
                    }
                    const auto& job = *candidates[index];
                    const auto& record = inputs[job.winningPluginIndex].snapshot
                        .Index().records[job.winningRecordIndex];
                    candidateJson += "{\"landscape\":" +
                        JsonString(FormKeyText(job.landscape)) + ',' +
                        RecordProvenanceFields(
                            inputs, job.winningPluginIndex, job.winningRecordIndex) +
                        ",\"raw_worldspace_form_id\":" +
                        std::to_string(record.worldspaceFormId) +
                        ",\"raw_cell_form_id\":" + std::to_string(record.cellFormId) +
                        ",\"child_group_type\":" +
                        std::to_string(record.cellChildGroupType) +
                        ",\"is_form_key_winner\":true}";
                }
                candidateJson += ']';
                const auto& job = *candidates.front();
                const auto& cellSource = cell->second.source;
                Emit(
                    "\"event\":\"land-supplier-conflict\",\"worldspace\":" +
                    JsonString(FormKeyText(job.worldspace)) +
                    ",\"cell\":" + JsonString(FormKeyText(job.cell)) +
                    ",\"candidate_scope\":\"current-form-key-winners-only\","
                    "\"order_semantics\":\"serialized-input-provenance-only\","
                    "\"native_supplier_status\":\"unresolved\","
                    "\"winning_cell_source\":{" +
                    RecordProvenanceFields(
                        inputs, cellSource.pluginIndex, cellSource.recordIndex) +
                    "},\"candidates\":" + candidateJson);
            }
        }

        // Fixed Dimensions worlds (DATA 0x40) always load the square
        // around WCTR. Confirmed on all 13 five-master 0x40 worlds with
        // grass, KatariahWorld and FallowstoneCaveWorldEnd included.
        std::optional<std::array<std::int32_t, 2>> FixedCenterOf(
            const WorldspaceDefinition& definition)
        {
            std::optional<std::array<std::int32_t, 2>> fixedCenterCell;
            if (definition.record.flags &&
                (*definition.record.flags & kWorldspaceFixedDimensions) != 0 &&
                definition.record.fixedCenterCell) {
                fixedCenterCell = std::array<std::int32_t, 2>{
                    (*definition.record.fixedCenterCell)[0],
                    (*definition.record.fixedCenterCell)[1],
                };
            }
            return fixedCenterCell;
        }
    }

    // The cells NGIO can load: temporary CELLs with coordinates, by world.
    void CompileRun::IndexExistingCells()
    {
        const auto cellIndexStarted = std::chrono::steady_clock::now();
        for (const auto& winner : winners) {
            const auto& input = inputs[winner.pluginIndex];
            const auto& record =
                input.snapshot.Index().records[winner.recordIndex];
            if (winner.deleted || record.type != kCell ||
                (record.flags & kRecordPersistentFlag) != 0 ||
                record.worldspaceFormId == 0) {
                continue;
            }
            const auto definition = cellDefinitions.find(MakeKey(winner.key));
            if (definition == cellDefinitions.end() ||
                !definition->second.record.coordinates) {
                continue;
            }
            const auto worldspace = resolver.ResolveReference(
                winner.pluginIndex,
                record.worldspaceFormId,
                OutOfRangeMasterPolicy::resolveToSource);
            if (!worldspace || !worldspace.value) {
                continue;
            }
            existingCells[MakeKey(*worldspace.value)].insert(
                *definition->second.record.coordinates);
            childCellAt.emplace(
                std::make_tuple(
                    MakeKey(*worldspace.value),
                    (*definition->second.record.coordinates)[0],
                    (*definition->second.record.coordinates)[1]),
                &definition->second);
        }
        phases.Part("plan-cells", "cell index", SecondsSince(cellIndexStarted));
    }

    // NGIO's PrecacheGrass schedule. Simulated before placement: the
    // neighbour LAND rule needs each cell's load centre.
    void CompileRun::SimulateSchedules()
    {
        phases.Mark("ngio-schedule");
        // Each world's schedule is independent; simulate them in parallel.
        for (const auto& entry : worldspaceDefinitions) {
            worldOrder.push_back(&entry);
        }
        const std::set<std::array<std::int32_t, 2>> noCells;
        schedules.resize(worldOrder.size());
        std::vector<float> scheduleSeconds(worldOrder.size(), -1.0F);
        ParallelFor(worldOrder.size(), cli.threads, [&](std::size_t index) {
            const ItemTimer timer{ scheduleSeconds[index] };
            const auto cells = existingCells.find(worldOrder[index]->first);
            schedules[index] = SimulateNgioWorldTaskSchedule(
                cells == existingCells.end() ? noCells : cells->second,
                kGridsToLoad,
                FixedCenterOf(worldOrder[index]->second));
        });
        phases.Items("ngio-schedule", scheduleSeconds, [&](std::size_t index) {
            return worldOrder[index]->second.record.editorId;
        });
        std::map<Key, std::size_t> worldIndexOf;
        for (std::size_t index = 0; index < worldOrder.size(); ++index) {
            worldIndexOf.emplace(worldOrder[index]->first, index);
        }
        for (auto& job : jobs) {
            const auto world = worldIndexOf.find(MakeKey(job.worldspace));
            if (world == worldIndexOf.end()) {
                continue;
            }
            const auto& centers = schedules[world->second].firstLoadCenter;
            const auto center = centers.find(job.coordinates);
            if (center != centers.end()) {
                job.ngioLoadCenter = center->second;
            }
        }
    }

    // The world whose LAND a world uses: itself, or a parent (PNAM 0x1).
    std::optional<Key> CompileRun::LandOwner(const Key& start) const
    {
        auto current = start;
        for (std::size_t depth = 0;
             depth <= worldspaceDefinitions.size();
             ++depth) {
            const auto found = worldspaceDefinitions.find(current);
            if (found == worldspaceDefinitions.end()) {
                return std::nullopt;
            }
            const auto& record = found->second.record;
            if (!record.parent ||
                (record.parent->flags &
                    kWorldspaceParentUseLandData) == 0) {
                return current;
            }
            if (!found->second.resolvedParent) {
                return std::nullopt;
            }
            current = MakeKey(*found->second.resolvedParent);
        }
        return std::nullopt;
    }

    // A cell of a child world built from its parent world's job.
    CellJob CompileRun::ChildWorldJob(
        const CellJob& parent,
        const Key& worldKey,
        const WorldspaceDefinition& definition,
        const std::array<std::int32_t, 2>& cell) const
    {
        auto clone = parent;
        clone.worldspaceEditorId = definition.record.editorId;
        clone.rawWorldspaceFlags = definition.record.flags;
        // The child's own CELL supplies the water level when it
        // has one.
        const auto childCell = childCellAt.find(
            std::make_tuple(worldKey, cell[0], cell[1]));
        const auto childIndex = worldspaceNodeIndexes.find(worldKey);
        if (childCell != childCellAt.end() &&
            childIndex != worldspaceNodeIndexes.end()) {
            clone.cellFlags = childCell->second->record.flags;
            clone.cellWaterLevel = childCell->second->record.waterLevel;
            clone.waterResolution = ResolveExteriorCellWater(
                childCell->second->record.flags,
                childCell->second->record.waterLevel,
                worldspaceWaterNodes,
                childIndex->second);
            clone.placementResult.reset();
        } else if (childIndex != worldspaceNodeIndexes.end()) {
            // No child CELL: the engine builds a temporary cell
            // that has no XCLW of its own. Its water is the child
            // world's default, following UseWaterData, and not
            // the parent CELL's level. Confirmed on 17 corpus
            // leaves in RiftenWorld, SolitudeWorld,
            // WhiterunDragonsreachWorld and WindhelmPitWorldspace.
            clone.waterResolution = ResolveWorldspaceDefaultWater(
                worldspaceWaterNodes,
                childIndex->second);
            clone.placementResult.reset();
        }
        return clone;
    }

    void CompileRun::ApplySchedule()
    {
        phases.Mark("ngio-task-grid");
        std::ranges::sort(jobs, [](const CellJob& left, const CellJob& right) {
            return std::tie(
                       left.worldspace.plugin,
                       left.worldspace.localId,
                       left.coordinates[1],
                       left.coordinates[0]) <
                std::tie(
                       right.worldspace.plugin,
                       right.worldspace.localId,
                       right.coordinates[1],
                       right.coordinates[0]);
        });
        neighborCache.Reset();
        EmitLandSupplierConflicts(jobs, inputs, cellDefinitions);

        // Publish exactly the cells NGIO's PrecacheGrass scheduler loads, and
        // build UseLandData child worlds from their parent's LAND. Both rules
        // are confirmed by experiments/engine-reference-sweep.md.
        std::map<std::tuple<Key, std::int32_t, std::int32_t>, std::size_t>
            jobByCell;
        for (std::size_t index = 0; index < jobs.size(); ++index) {
            jobByCell.emplace(
                std::make_tuple(
                    MakeKey(jobs[index].worldspace),
                    jobs[index].coordinates[0],
                    jobs[index].coordinates[1]),
                index);
        }

        std::vector<CellJob> scheduled;
        scheduled.reserve(jobs.size());
        for (std::size_t worldIndex = 0; worldIndex < worldOrder.size(); ++worldIndex) {
            const auto& worldKey = worldOrder[worldIndex]->first;
            const auto& definition = worldOrder[worldIndex]->second;
            const auto cells = existingCells.find(worldKey);
            const auto fixedCenterCell = FixedCenterOf(definition);
            const auto& schedule = schedules[worldIndex];
            const auto generationsAt =
                [&](const std::array<std::int32_t, 2>& cell) -> std::size_t {
                const auto found = schedule.generations.find(cell);
                return found == schedule.generations.end() ? 1u : found->second;
            };
            const auto loadCenterAt = [&](const std::array<std::int32_t, 2>& cell)
                -> std::optional<std::array<std::int32_t, 2>> {
                const auto found = schedule.firstLoadCenter.find(cell);
                if (found == schedule.firstLoadCenter.end()) {
                    return std::nullopt;
                }
                return found->second;
            };
            const auto owner = LandOwner(worldKey);
            std::size_t kept = 0;
            std::size_t omitted = 0;
            std::size_t parentLand = 0;
            std::size_t missingParentLand = 0;
            if (owner && *owner != worldKey) {
                for (const auto& cell : schedule.loadedCells) {
                    const auto source = jobByCell.find(
                        std::make_tuple(*owner, cell[0], cell[1]));
                    if (source == jobByCell.end()) {
                        ++missingParentLand;
                        continue;
                    }
                    auto clone = ChildWorldJob(jobs[source->second], worldKey, definition, cell);
                    clone.ngioGenerations = generationsAt(cell);
                    clone.ngioLoadCenter = loadCenterAt(cell);
                    scheduled.push_back(std::move(clone));
                    ++parentLand;
                }
                for (const auto& job : jobs) {
                    omitted += MakeKey(job.worldspace) == worldKey;
                }
            } else {
                for (const auto& job : jobs) {
                    if (MakeKey(job.worldspace) != worldKey) {
                        continue;
                    }
                    if (schedule.loadedCells.contains(job.coordinates)) {
                        scheduled.push_back(job);
                        scheduled.back().ngioGenerations =
                            generationsAt(job.coordinates);
                        scheduled.back().ngioLoadCenter =
                            loadCenterAt(job.coordinates);
                        ++kept;
                    } else {
                        ++omitted;
                    }
                }
            }
            Emit(
                "\"event\":\"ngio-task-grid\",\"worldspace\":" +
                JsonString(FormKeyText(FormKey{
                    worldKey.first, worldKey.second })) +
                ",\"editor_id\":" + JsonString(definition.record.editorId) +
                ",\"existing_cells\":" +
                std::to_string(cells == existingCells.end() ?
                    0u : cells->second.size()) +
                ",\"centers\":" + std::to_string(schedule.centers.size()) +
                ",\"center_list\":[" + [&] {
                    std::string list;
                    for (const auto& center : schedule.centers) {
                        if (!list.empty()) {
                            list += ",";
                        }
                        list += "[" + std::to_string(center[0]) + "," +
                            std::to_string(center[1]) + "]";
                    }
                    return list;
                }() + "]" +
                ",\"fixed_center_cell\":" + (fixedCenterCell ?
                    "[" + std::to_string((*fixedCenterCell)[0]) + "," +
                        std::to_string((*fixedCenterCell)[1]) + "]" :
                    std::string("null")) +
                ",\"loaded_cells\":" +
                std::to_string(schedule.loadedCells.size()) +
                ",\"land_owner\":" + (owner ? JsonString(FormKeyText(
                    FormKey{ owner->first, owner->second })) :
                    std::string("null")) +
                ",\"kept_jobs\":" + std::to_string(kept) +
                ",\"omitted_jobs\":" + std::to_string(omitted) +
                ",\"parent_land_jobs\":" + std::to_string(parentLand) +
                ",\"loaded_cells_without_parent_land\":" +
                std::to_string(missingParentLand));
        }
        jobs = std::move(scheduled);
        neighborCache.Reset();
    }
}
