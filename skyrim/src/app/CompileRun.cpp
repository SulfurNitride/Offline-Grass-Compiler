#include "CompileRun.h"

#include <utility>

namespace ogc
{
    std::string FoldAsciiCase(std::string_view value)
    {
        std::string folded(value);
        for (auto& character : folded) {
            if (character >= 'A' && character <= 'Z') {
                character = static_cast<char>(character - 'A' + 'a');
            }
        }
        return folded;
    }

    CompileRun::CompileRun(CompilePlanCliOptions options) :
        cli(std::move(options)),
        typeDuplicationPolicy(cli.ngioExtendGrassCount ?
            CgidTypeDuplicationPolicy::ngioExtendGrassCount :
            CgidTypeDuplicationPolicy::stockEngine)
    {
    }

    // The winning records grass depends on.
    bool CompileRun::IndexRecords()
    {
        phases.Mark("index-records");
        if (!IndexWorldspaces() || !IndexGrasses()) {
            return false;
        }
        IndexWorldspaceWater();
        return IndexLandscapeTextures() && IndexCells();
    }

    bool CompileRun::Generate()
    {
        // Inputs: settings, plugins, archives.
        if (!ReadSettings() || !ReportStart() || !ScanPlugins()) {
            return false;
        }
        if (cli.objectAware) {
            StartObjectScene();  // in the background, until PrepareObjectScene
        }
        if (!ResolveLoadOrder()) {
            return false;
        }

        if (!IndexRecords() || !SelectWorldspaces()) {
            return false;
        }

        // One job per cell with land, and when NGIO would load it.
        if (!PlanCells()) {
            return false;
        }
        IndexExistingCells();
        SimulateSchedules();
        if (cli.objectAware && !PrepareObjectScene()) {
            return false;
        }

        // Grass positions, then the cells NGIO visits, then their files.
        phases.Mark("ngio-radius");
        if (objectScene.world) {
            DeriveCheckRadii();
        }
        if (!PlaceCells()) {
            return false;
        }
        ApplySchedule();
        if (!ResolveGeometry()) {
            return false;
        }
        AssembleCells();

        // Nothing is written unless every cell can be.
        OmitSupersededLands();
        ChooseLeaves();
        if (preflightReady && !CheckExistingOutput()) {
            return false;
        }
        SettleLeaves();
        ReportPreflight();
        return !preflightReady || WriteFiles();
    }
}
