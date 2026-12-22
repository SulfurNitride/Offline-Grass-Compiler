#include "CompileRun.h"

#include "Events.h"

#include "ogc/records/PluginScanner.h"

#include <algorithm>
#include <cctype>
#include <tuple>

namespace ogc
{
    namespace
    {
        // Marks the scene's instances whose base object is in a form list.
        std::size_t MarkInstances(
            const NgioCollisionWorld& world,
            const FormIdResolver& resolver,
            const NgioFormList& list,
            std::vector<std::uint8_t>& marks)
        {
            std::size_t marked = 0;
            marks.assign(world.InstanceCount(), 0);
            for (std::uint32_t i = 0; i < world.InstanceCount(); ++i) {
                const auto& instance = world.Instance(i);
                const auto runtime = resolver.EncodeRuntimeFormId(
                    FormKey{ instance.basePlugin, instance.baseLocalId });
                if (runtime.error.empty() && list.runtimeIds.contains(runtime.value)) {
                    marks[i] = 1;
                    ++marked;
                }
            }
            return marked;
        }
    }

    bool CompileRun::PrepareObjectScene()
    {
        phases.Mark("object-scene-wait");
        objectScene = objectSceneBuild.get();
        phases.Mark("object-settings");
        if (!objectScene.world) {
            EmitError("object-aware scene: " + objectScene.error);
            return false;
        }
        objectCapsule.audit = cli.improvedAudit.has_value();
        for (const auto* entry : worldOrder) {
            std::string plugin = entry->first.first;
            for (auto& c : plugin) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            const auto found = objectScene.worldspaces.find({ plugin, entry->first.second });
            if (found != objectScene.worldspaces.end()) {
                objectWorldOf[entry->second.record.editorId] = found->second;
            }
        }
        // NGIO's [RayCastConfig] values (RaycastHelper.cpp at 0173e22).
        objectCapsule.improved = cli.improved;
        if (cli.improvedFootprint) {
            objectCapsule.improvedFootprint = static_cast<float>(*cli.improvedFootprint);
        }
        objectCapsule.improvedTrunks = !cli.improvedNoTrunks;
        if (cli.ngioRayHeight) objectCapsule.height = static_cast<float>(*cli.ngioRayHeight);
        if (cli.ngioRayDepth) objectCapsule.depth = static_cast<float>(*cli.ngioRayDepth);
        if (cli.ngioRayWidth) objectCapsule.fixedWidth = *cli.ngioRayWidth;
        if (cli.ngioRayWidthMultiplier) objectCapsule.widthMultiplier = *cli.ngioRayWidthMultiplier;
        if (cli.ngioCollisionLayers) {
            const auto layers = ParseNgioCollisionLayers(*cli.ngioCollisionLayers);
            if (!layers.error.empty()) {
                EmitError("--ngio-collision-layers: " + layers.error);
                return false;
            }
            objectCapsule.layerMask = layers.mask;
        }
        ObjectSettingsReport report;
        ReadNgioFormLists(report);
        if (objectCapsule.fixedWidth > 0.0) {
            objectCapsule.radius = NgioCheckRadius(objectCapsule, std::nullopt);
        }
        ReportObjectSettings(report);
        OrderNgioWorlds();
        ReportObjectScene();
        return true;
    }

    // A form exists when its own plugin defines it (LookupForm).
    bool CompileRun::FormExists(const FormKey& key) const
    {
        for (std::size_t p = 0; p < inputs.size(); ++p) {
            if (NormalizePluginName(inputs[p].snapshot.Header().name) != key.plugin) {
                continue;
            }
            for (const auto& record : inputs[p].snapshot.Index().records) {
                if ((record.formId & 0xFFFFFFu) != (key.localId & 0xFFFFFFu)) continue;
                const auto resolved = resolver.ResolveRecord(p, record.formId);
                if (resolved.error.empty() && resolved.value.plugin == key.plugin &&
                    resolved.value.localId == key.localId) {
                    return true;
                }
            }
        }
        return false;
    }

    void CompileRun::ReadNgioFormLists(ObjectSettingsReport& report)
    {
        const auto formExists = [&](const FormKey& key) {
            return FormExists(key);
        };
        const auto noteWarnings = [&](std::string_view setting, const NgioFormList& list) {
            for (const auto& warning : list.warnings) {
                if (!report.warnings.empty()) report.warnings += ',';
                report.warnings += JsonString(std::string(setting) + " " + warning);
            }
        };
        if (cli.ngioIgnoreForms) {
            const auto list = ParseNgioFormList(*cli.ngioIgnoreForms, resolver, formExists);
            noteWarnings("Ray-cast-ignore-forms", list);
            report.ignoredForms = list.runtimeIds.size();
            if (!list.runtimeIds.empty()) {
                report.ignoredInstances = MarkInstances(
                    *objectScene.world, resolver, list, objectIgnoredInstances);
                objectCapsule.ignoredInstances = &objectIgnoredInstances;
            }
        }
        if (cli.ngioIgnoreGrassForms) {
            objectIgnoredGrass = ParseNgioFormList(
                *cli.ngioIgnoreGrassForms, resolver, formExists);
            noteWarnings("Ray-cast-ignore-grass-forms", objectIgnoredGrass);
            if (!objectIgnoredGrass.runtimeIds.empty()) {
                objectCapsule.ignoredGrass = &objectIgnoredGrass.runtimeIds;
            }
        }
        if (cli.ngioGrassCliffs) {
            const auto list = ParseNgioFormList(
                cli.ngioGrassCliffForms ? *cli.ngioGrassCliffForms :
                    std::string(kNgioDefaultCliffForms),
                resolver, formExists);
            noteWarnings("Grass-cliffs-forms", list);
            report.cliffForms = list.runtimeIds.size();
            report.cliffInstances = MarkInstances(
                *objectScene.world, resolver, list, objectCliffInstances);
            objectCapsule.cliffs = true;
            objectCapsule.cliffInstances = &objectCliffInstances;
        }
    }

    void CompileRun::ReportObjectSettings(const ObjectSettingsReport& report) const
    {
        Emit(
            "\"event\":\"object-settings\",\"height\":" + JsonNumber(objectCapsule.height) +
            ",\"depth\":" + JsonNumber(objectCapsule.depth) +
            ",\"layer_mask\":" + std::to_string(objectCapsule.layerMask) +
            ",\"width\":" + JsonNumber(static_cast<float>(objectCapsule.fixedWidth)) +
            ",\"width_multiplier\":" + JsonNumber(static_cast<float>(objectCapsule.widthMultiplier)) +
            ",\"ignored_forms\":" + std::to_string(report.ignoredForms) +
            ",\"ignored_instances\":" + std::to_string(report.ignoredInstances) +
            ",\"ignored_grass_forms\":" + std::to_string(objectIgnoredGrass.runtimeIds.size()) +
            ",\"grass_cliffs\":" + std::string(cli.ngioGrassCliffs ? "true" : "false") +
            ",\"improved\":" + std::string(cli.improved ? "true" : "false") +
            ",\"improved_footprint\":" + JsonNumber(objectCapsule.improvedFootprint) +
            ",\"improved_trunks\":" + std::string(objectCapsule.improvedTrunks ? "true" : "false") +
            ",\"improved_visual\":" + std::string(cli.improved && !cli.improvedNoVisual ? "true" : "false") +
            ",\"cliff_forms\":" + std::to_string(report.cliffForms) +
            ",\"cliff_instances\":" + std::to_string(report.cliffInstances) +
            ",\"warnings\":[" + report.warnings + "]");
    }

    // NGIO's world order: the TESDataHandler WRLD form array (each world
    // where its defining plugin adds it), run from the back.
    void CompileRun::OrderNgioWorlds()
    {
        for (std::size_t p = 0; p < inputs.size(); ++p) {
            const auto name = NormalizePluginName(inputs[p].snapshot.Header().name);
            for (const auto& record : inputs[p].snapshot.Index().records) {
                if (record.type != kWorldspace) {
                    continue;
                }
                const auto key = resolver.ResolveRecord(p, record.formId);
                if (key && key.value.plugin == name) {
                    objectWorldVisitOrder.push_back(MakeKey(key.value));
                }
            }
        }
        std::reverse(objectWorldVisitOrder.begin(), objectWorldVisitOrder.end());
        for (std::size_t index = 0; index < worldOrder.size(); ++index) {
            objectScheduleOf.emplace(worldOrder[index]->first, index);
        }
    }

    void CompileRun::ReportObjectScene() const
    {
        const auto& counters = objectScene.counters;
        std::string unsupported;
        for (const auto& [type, count] : objectScene.unsupported) {
            if (!unsupported.empty()) {
                unsupported += ',';
            }
            unsupported += JsonString(type) + ':' + std::to_string(count);
        }
        // Visual meshes (--improved): shapes read, by verdict.
        std::string visualShapes;
        for (const auto& [verdict, count] : objectScene.visualShapes) {
            if (!visualShapes.empty()) {
                visualShapes += ',';
            }
            visualShapes += JsonString(verdict) + ':' + std::to_string(count);
        }
        Emit(
            "\"event\":\"object-scene\",\"references\":" +
            std::to_string(counters.references) +
            ",\"disabled\":" + std::to_string(counters.disabledReferences) +
            ",\"without_model\":" + std::to_string(counters.referencesWithoutModel) +
            ",\"missing_asset\":" + std::to_string(counters.referencesMissingAsset) +
            ",\"undecoded_model\":" + std::to_string(counters.referencesUndecodedModel) +
            ",\"without_collision\":" + std::to_string(counters.referencesWithoutCollision) +
            ",\"instances\":" + std::to_string(counters.instances) +
            ",\"models\":" + std::to_string(counters.models) +
            ",\"pieces\":" + std::to_string(counters.pieces) +
            // Fixed: the radius is derived later (object-capsule-radius).
            ",\"capsule_radius\":null"
            ",\"unsupported\":{" + unsupported + "}" +
            ",\"visual_models\":" + std::to_string(counters.visualModels) +
            ",\"visual_triangles\":" + std::to_string(counters.visualTriangles) +
            ",\"visual_instances\":" + std::to_string(counters.visualInstances) +
            ",\"visual_shapes\":{" + visualShapes + "}");
    }

    // NGIO's visits in order; a restart begins a new process after
    // the named centre (--ngio-restart-after).
    std::vector<CompileRun::NgioVisit> CompileRun::PlanNgioVisits(
        std::size_t& launches) const
    {
        std::vector<NgioVisit> visits;
        std::size_t launch = 0;
        for (const auto& world : objectWorldVisitOrder) {
            const auto schedule = objectScheduleOf.find(world);
            if (schedule == objectScheduleOf.end()) {
                continue;
            }
            const auto definition = worldspaceDefinitions.find(world);
            const auto editor = definition == worldspaceDefinitions.end() ?
                std::string() : FoldAsciiCase(definition->second.record.editorId);
            for (const auto& centre : schedules[schedule->second].centers) {
                visits.push_back({ world, schedule->second, centre, launch });
                for (const auto& restart : cli.ngioRestartsAfter) {
                    if (FoldAsciiCase(restart.worldspace) == editor &&
                        restart.x == centre[0] && restart.y == centre[1]) {
                        ++launch;
                    }
                }
            }
        }
        launches = launch + 1;
        return visits;
    }

    // NGIO keeps its first check's radius for the process. The first check is
    // the first candidate of the first cell NGIO generates that has one:
    // worlds in reverse form-array order (0173e22 src/GidFileCache.cpp:388-409,
    // 435-440), load centres in schedule order, the centre cell first
    // (Inference, 3 of 3 launches), then the visit's other new cells
    // row by row from the bottom left. A cell's first candidate does not
    // depend on the radius, so the cells are placed until one has one.
    void CompileRun::DeriveCheckRadii()
    {
        std::map<std::tuple<Key, std::int32_t, std::int32_t>, std::size_t> jobAt;
        for (std::size_t index = 0; index < jobs.size(); ++index) {
            jobAt.emplace(std::make_tuple(MakeKey(jobs[index].worldspace),
                jobs[index].coordinates[0], jobs[index].coordinates[1]), index);
        }
        std::size_t launches = 0;
        const auto visits = PlanNgioVisits(launches);
        objectLaunchRadius.assign(launches, objectCapsule.radius);
        std::vector<std::string> decidedAt(launches);
        std::vector<bool> derived(launches, false);
        for (const auto& visit : visits) {
            objectVisitLaunch.emplace(
                std::make_tuple(visit.world, visit.centre[0], visit.centre[1]), visit.launch);
            objectWorldFirstLaunch.emplace(visit.world, visit.launch);
            if (derived[visit.launch]) {
                continue;
            }
            const auto& plan = schedules[visit.schedule];
            const auto& centre = visit.centre;
            // A process's first check is in the first cell NGIO loads:
            // the grid row by row from the bottom left (runs C and C2).
            std::vector<std::array<std::int32_t, 2>> cells;
            for (std::int32_t dy = -kGridsToLoad / 2; dy <= kGridsToLoad / 2; ++dy) {
                for (std::int32_t dx = -kGridsToLoad / 2; dx <= kGridsToLoad / 2; ++dx) {
                    cells.push_back({ centre[0] + dx, centre[1] + dy });
                }
            }
            for (const auto& cell : cells) {
                const auto first = plan.firstLoadCenter.find(cell);
                if (first == plan.firstLoadCenter.end() || first->second != centre) {
                    continue;
                }
                const auto found = jobAt.find(std::make_tuple(visit.world, cell[0], cell[1]));
                if (found == jobAt.end()) {
                    continue;
                }
                const auto& job = jobs[found->second];
                std::string error;
                const auto landscape = PlannedLandscape(job, error);
                if (!landscape) {
                    continue;
                }
                std::optional<float> radius;
                (void)PlaceCell(job, *landscape, &radius);
                if (radius) {
                    objectLaunchRadius[visit.launch] = *radius;
                    derived[visit.launch] = true;
                    decidedAt[visit.launch] = job.worldspaceEditorId + "(" +
                        std::to_string(cell[0]) + "," + std::to_string(cell[1]) + ")";
                    break;
                }
            }
        }
        objectChecks = 0;
        objectRejections = 0;
        for (std::size_t l = 0; l < objectLaunchRadius.size(); ++l) {
            Emit("\"event\":\"object-capsule-radius\",\"launch\":" +
                std::to_string(l + 1) + ",\"radius\":" +
                std::to_string(objectLaunchRadius[l]) + ",\"source\":" +
                JsonString(derived[l] ? "first-check" : "default") +
                ",\"cell\":" + JsonString(decidedAt[l]));
        }
        objectCapsule.radius = objectLaunchRadius.front();
    }
}
