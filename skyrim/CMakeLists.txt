# Skyrim Special Edition: Grass/*.cgid as the game or NGIO writes them.
# The version is the one of the release tag skyrim-vVERSION.
project(OfflineGrassSkyrim VERSION 1.2.3 LANGUAGES CXX)

add_library(
    offline_grass_skyrim
    src/grass/BaseLandCompiler.cpp
    src/grass/CompactPlacement.cpp
    src/grass/GrassPlacement.cpp
    src/grass/GrassRandom.cpp
    src/grass/Half.cpp
    src/grass/LandscapeGrass.cpp
    src/grass/LandscapeSurface.cpp
    src/grass/PackedInstance.cpp
    src/cgid/Cgid.cpp
    src/cgid/CgidFile.cpp
    src/cgid/CgidOutputRun.cpp
    src/cgid/GrassCacheFilename.cpp
    src/cgid/GrassGeometryCatalog.cpp
    src/cgid/LogicalCgidAssembler.cpp
    src/app/CompilePlanCli.cpp
    src/app/CompileRun.cpp
    src/app/CompileRunAssemble.cpp
    src/app/CompileRunInputs.cpp
    src/app/CompileRunObjects.cpp
    src/app/CompileRunPlace.cpp
    src/app/CompileRunPlan.cpp
    src/app/CompileRunRecords.cpp
    src/app/CompileRunSchedule.cpp
    src/app/CompileRunSummary.cpp
    src/app/CompileRunWorldspaces.cpp
    src/app/CompileRunWrite.cpp
    src/app/Events.cpp
)
add_library(OfflineGrass::Skyrim ALIAS offline_grass_skyrim)
target_compile_definitions(offline_grass_skyrim PUBLIC OGC_VERSION="${PROJECT_VERSION}")
target_include_directories(offline_grass_skyrim PUBLIC include)
target_link_libraries(offline_grass_skyrim PUBLIC OfflineGrass::Core)
ogc_warnings(offline_grass_skyrim)

# The shipped programs.
ogc_add_program(offline_compile_plan tools/CompilePlan.cpp OfflineGrass::Skyrim)
ogc_add_program(offline_cgid_inspect tools/CgidInspect.cpp OfflineGrass::Skyrim)
ogc_add_program(offline_cgid_corpus_compare tools/CgidCorpusCompare.cpp OfflineGrass::Skyrim)
# Development tool: plugin records.
ogc_add_program(offline_plugin_scan tools/PluginScan.cpp OfflineGrass::Skyrim)

if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    ogc_add_test(offline_compile_plan_cli_tests tests/app/CompilePlanCliTests.cpp OfflineGrass::Skyrim)
    ogc_add_test(offline_cgid_output_run_tests tests/cgid/CgidOutputRunTests.cpp OfflineGrass::Skyrim)
    ogc_add_test(offline_compact_placement_tests tests/grass/CompactPlacementTests.cpp OfflineGrass::Skyrim)
    ogc_add_test(offline_grass_core_tests tests/grass/PackedInstanceTests.cpp OfflineGrass::Skyrim)
    ogc_add_test(offline_nif_geometry_tests tests/cgid/NifGeometryTests.cpp OfflineGrass::Skyrim)

    # Parses a generated plugin with the production scanner, so the generator
    # below is not its own judge.
    add_executable(
        offline_land_texture_selection_fixture_v3_parser_tests
        tests/LandTextureSelectionFixtureV3ParserTests.cpp
    )
    target_link_libraries(
        offline_land_texture_selection_fixture_v3_parser_tests
        PRIVATE OfflineGrass::Skyrim
    )
    add_test(
        NAME offline_land_texture_selection_fixture_v3_round_trip
        COMMAND ${CMAKE_COMMAND}
            -DPYTHON=${Python3_EXECUTABLE}
            -DGENERATOR=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/generate_land_texture_selection_fixture_v3.py
            -DPARSER=$<TARGET_FILE:offline_land_texture_selection_fixture_v3_parser_tests>
            -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/land_texture_selection_fixture_v3_test
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/LandTextureSelectionFixtureV3Integration.cmake
    )

    # Whole builds of generated plugins through the real program.
    add_test(
        NAME offline_compile_plan_publication_gate_integration
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/CompilePlanPublicationGateIntegration.py
            --compiler $<TARGET_FILE:offline_compile_plan>
    )
endif()
