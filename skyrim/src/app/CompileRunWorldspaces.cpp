#include "CompileRun.h"

#include "Events.h"

#include <map>
#include <set>
#include <string>
#include <string_view>

namespace ogc
{
    namespace
    {
        // Name -> as written. NGIO splits at semicolons, drops empty parts,
        // keeps spaces and ignores case (NGIO-NG 0173e22
        // src/GidFileCache.cpp:373-386, include/GrassControl/Util.h:94-111).
        std::map<std::string, std::string> SplitWorldspaces(std::string_view list)
        {
            std::map<std::string, std::string> names;
            while (!list.empty()) {
                const auto end = list.find(';');
                const auto name = list.substr(0, end);
                if (!name.empty()) {
                    names.emplace(FoldAsciiCase(name), name);
                }
                list = end == std::string_view::npos ? std::string_view{} : list.substr(end + 1);
            }
            return names;
        }

        // NGIO's choice (src/GidFileCache.cpp:388-401).
        class WorldspaceFilter
        {
        public:
            explicit WorldspaceFilter(const CompilePlanCliOptions& cli) :
                only(SplitWorldspaces(cli.onlyWorldspaces)),
                skip(SplitWorldspaces(cli.skipWorldspaces))
            {
            }

            [[nodiscard]] bool Active() const { return !only.empty() || !skip.empty(); }
            [[nodiscard]] const auto& Names() const { return only.empty() ? skip : only; }
            [[nodiscard]] bool Selects(std::string_view editorId) const
            {
                const auto name = FoldAsciiCase(editorId);
                return only.empty() ? !skip.contains(name) : only.contains(name);
            }

        private:
            std::map<std::string, std::string> only;
            std::map<std::string, std::string> skip;
        };
    }

    bool CompileRun::SelectWorldspaces()
    {
        const WorldspaceFilter filter(cli);
        std::set<std::string> known;
        std::string skipped;
        std::set<Key> owners;
        for (const auto& entry : worldspaceDefinitions) {
            const auto& editorId = entry.second.record.editorId;
            known.insert(FoldAsciiCase(editorId));
            if (!filter.Selects(editorId)) {
                skipped += (skipped.empty() ? "" : ",") + JsonString(editorId);
                continue;
            }
            worldOrder.push_back(&entry);
            owners.insert(entry.first);
            if (const auto owner = LandOwner(entry.first)) {
                owners.insert(*owner);
            }
        }
        if (!filter.Active()) {
            return true;
        }
        landWorlds = std::move(owners);
        std::string unknown;
        for (const auto& [name, written] : filter.Names()) {
            if (!known.contains(name)) {
                unknown += (unknown.empty() ? "" : ",") + JsonString(written);
            }
        }
        Emit(
            "\"event\":\"worldspace-filter\",\"selected\":" +
            std::to_string(worldOrder.size()) +
            ",\"skipped\":[" + skipped + "],\"unknown\":[" + unknown + "]");
        if (worldOrder.empty()) {
            EmitError("no worldspace is selected: the names chosen are not in the load order, "
                "or every worldspace is skipped");
            return false;
        }
        return true;
    }

    bool CompileRun::ListWorldspaces()
    {
        // The records alone say where grass can grow; no meshes are read.
        if (!ReportStart() || !ScanPlugins() || !ResolveLoadOrder() || !IndexRecords()) {
            return false;
        }
        for (const auto& entry : worldspaceDefinitions) {
            worldOrder.push_back(&entry);
        }
        if (!PlanCells()) {
            return false;
        }
        IndexExistingCells();
        SimulateSchedules();
        ApplySchedule();

        // By name, as the options select them; a child world's jobs have its
        // name and its parent's form.
        struct Counts
        {
            std::size_t cells{};
            std::size_t grassCells{};
        };
        std::map<std::string, Counts> counts;
        for (const auto& job : jobs) {
            auto& count = counts[FoldAsciiCase(job.worldspaceEditorId)];
            ++count.cells;
            count.grassCells += job.grassTypes != 0 &&
                (job.rawWorldspaceFlags.value_or(0) & kWorldspaceNoGrass) == 0;
        }
        const WorldspaceFilter filter(cli);
        std::map<std::string, std::string> events;
        for (const auto& [key, definition] : worldspaceDefinitions) {
            const auto& editorId = definition.record.editorId;
            const auto name = FoldAsciiCase(editorId);
            const auto count = counts[name];
            events.emplace(name,
                "\"event\":\"worldspace-choice\",\"editor_id\":" + JsonString(editorId) +
                ",\"selected\":" + (filter.Selects(editorId) ? "true" : "false") +
                ",\"grass_cells\":" + std::to_string(count.grassCells) +
                ",\"cells\":" + std::to_string(count.cells) +
                ",\"form_key\":" + JsonString(FormKeyText(FormKey{ key.first, key.second })));
        }
        for (const auto& [name, event] : events) {
            Emit(event);
        }
        return true;
    }
}
