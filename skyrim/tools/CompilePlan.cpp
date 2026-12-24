#include "ogc/app/CompilePlanCli.h"

#include "../src/app/CompileRun.h"
#include "../src/app/Events.h"

#include <cstdio>
#include <cstdlib>
#include <iostream>

// offline_compile_plan: builds the grass cache of a load order.
// The work is in src/app/CompileRun.h, one source file per stage.
int main(int argc, char** argv)
{
    auto cli = ogc::ParseCompilePlanCliArguments(argc, argv);
    if (cli.status == ogc::CompilePlanCliStatus::help) {
        std::cout << ogc::CompilePlanCliHelpText() << std::flush;
        return EXIT_SUCCESS;
    }
    if (cli.status == ogc::CompilePlanCliStatus::version) {
        std::cout << ogc::CompilePlanCliVersionText() << std::flush;
        return EXIT_SUCCESS;
    }
    if (!cli) {
        ogc::EmitError(cli.error);
        return EXIT_FAILURE;
    }

    const bool list = cli.options.listWorldspaces;
    ogc::CompileRun run(std::move(cli.options));
    if (list) {
        return run.ListWorldspaces() ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    if (!run.Generate()) {
        return EXIT_FAILURE;
    }
    const int exitCode = run.Summarize() ? EXIT_SUCCESS : EXIT_FAILURE;
    // Every file is published and every event flushed. Skip tearing down the
    // tens of millions of small allocations: the OS reclaims them at once,
    // whereas freeing them one by one took minutes under Wine's heap.
    std::cout.flush();
    std::cerr.flush();
    std::fflush(nullptr);
    std::_Exit(exitCode);
}
