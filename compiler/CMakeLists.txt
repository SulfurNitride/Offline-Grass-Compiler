cmake_minimum_required(VERSION 3.24)

project(
    OfflineGrassCore
    VERSION 1.2.3
    LANGUAGES CXX
)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(CTest)
find_package(ZLIB REQUIRED)
find_package(lz4 CONFIG QUIET)

# Lower groups do not use higher ones; docs/START_HERE.md describes each.
add_library(
    offline_grass_core
    src/records/BaseObjectRecords.cpp
    src/records/EnableStateGraph.cpp
    src/records/GrassRecords.cpp
    src/records/LandscapeRecords.cpp
    src/records/LargeReferenceOccurrences.cpp
    src/records/LoadOrder.cpp
    src/records/PhysicalReferenceIndex.cpp
    src/records/PlacedReferenceRecords.cpp
    src/records/PluginScanner.cpp
    src/records/RecordReader.cpp
    src/records/WinningRecordIndex.cpp
    src/records/WorldspaceRecords.cpp
    src/settings/GrassSettings.cpp
    src/assets/AssetProvider.cpp
    src/assets/AssetSourceConfig.cpp
    src/assets/BsaAssetSource.cpp
    src/nif/CollisionGeometry.cpp
    src/nif/NifBlockDirectory.cpp
    src/nif/NifCompressedMeshData.cpp
    src/nif/NifCompressedMeshGeometry.cpp
    src/nif/NifGeometry.cpp
    src/grass/BaseLandCompiler.cpp
    src/grass/CompactPlacement.cpp
    src/grass/GrassPlacement.cpp
    src/grass/GrassRandom.cpp
    src/grass/Half.cpp
    src/grass/LandscapeGrass.cpp
    src/grass/LandscapeSurface.cpp
    src/grass/PackedInstance.cpp
    src/collision/ImprovedAudit.cpp
    src/collision/NativeRefrRotation.cpp
    src/collision/NgioCollisionRay.cpp
    src/collision/NgioCollisionWorld.cpp
    src/collision/NgioCollisionWorldBuild.cpp
    src/collision/NgioFormList.cpp
    src/collision/NgioGeometry.cpp
    src/collision/NgioGrassCliff.cpp
    src/collision/NgioImproved.cpp
    src/collision/NgioModelExtract.cpp
    src/collision/NgioSceneQuery.cpp
    src/collision/NgioTaskSchedule.cpp
    src/collision/NgioVisualMesh.cpp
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
    src/app/CompileRunWrite.cpp
    src/app/Events.cpp
)
add_library(OfflineGrass::Core ALIAS offline_grass_core)

target_compile_features(offline_grass_core PUBLIC cxx_std_20)
target_compile_definitions(
    offline_grass_core
    PUBLIC OGC_VERSION="${PROJECT_VERSION}"
)
target_include_directories(
    offline_grass_core
    PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_link_libraries(offline_grass_core PUBLIC ZLIB::ZLIB)

# Without LZ4 the compiler cannot read the game's own compressed BSAs. Some
# distributions ship the library without its CMake package.
if(TARGET lz4::lz4)
    set(ogc_lz4 lz4::lz4)
elseif(TARGET LZ4::lz4)
    set(ogc_lz4 LZ4::lz4)
else()
    find_path(OGC_LZ4_INCLUDE_DIR lz4frame.h)
    find_library(OGC_LZ4_LIBRARY lz4)
    if(OGC_LZ4_INCLUDE_DIR AND OGC_LZ4_LIBRARY)
        set(ogc_lz4 "${OGC_LZ4_LIBRARY}")
        target_include_directories(
            offline_grass_core PRIVATE "${OGC_LZ4_INCLUDE_DIR}")
    endif()
endif()
if(ogc_lz4)
    target_link_libraries(offline_grass_core PRIVATE "${ogc_lz4}")
    target_compile_definitions(offline_grass_core PRIVATE OGC_HAVE_LZ4_FRAME=1)
else()
    message(WARNING "LZ4 not found: compressed Skyrim SE BSAs will be refused")
endif()

if(MSVC)
    target_compile_options(
        offline_grass_core
        PRIVATE /W4 /WX /permissive- /EHsc /utf-8
        PUBLIC /fp:strict
    )
else()
    target_compile_options(
        offline_grass_core
        PRIVATE -Wall -Wextra -Wpedantic -Werror
        PUBLIC -fno-fast-math -ffp-contract=off
    )
    # Interval certificates require individual rounded operations. Propagate
    # strict arithmetic to inline consumers and prevent a global -ffast-math
    # link flag from injecting startup code that enables FTZ/DAZ.
    target_link_options(offline_grass_core INTERFACE -fno-fast-math)
endif()

# The shipped programs.
function(ogc_add_program name source)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE OfflineGrass::Core)
endfunction()

ogc_add_program(offline_compile_plan tools/CompilePlan.cpp)
if(WIN32)
    target_sources(offline_compile_plan PRIVATE tools/utf8.manifest)
endif()
ogc_add_program(offline_cgid_inspect tools/CgidInspect.cpp)
ogc_add_program(offline_cgid_corpus_compare tools/CgidCorpusCompare.cpp)

# Development tools: plugin records, and the visual mesh decoder's reading of
# NIF files in the same columns as research/tools/nifly-shape-report.
ogc_add_program(offline_plugin_scan tools/PluginScan.cpp)
ogc_add_program(offline_visual_shape_report tools/VisualShapeReport.cpp)

if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)

    function(ogc_add_test name source)
        add_executable(${name} ${source})
        target_link_libraries(${name} PRIVATE OfflineGrass::Core)
        add_test(NAME ${name} COMMAND ${name})
    endfunction()

    ogc_add_test(offline_compile_plan_cli_tests tests/app/CompilePlanCliTests.cpp)
    ogc_add_test(offline_asset_source_config_tests tests/assets/AssetSourceConfigTests.cpp)
    ogc_add_test(offline_cgid_output_run_tests tests/cgid/CgidOutputRunTests.cpp)
    ogc_add_test(offline_ngio_collision_world_tests tests/collision/NgioCollisionWorldTests.cpp)
    ogc_add_test(offline_ngio_form_list_tests tests/collision/NgioFormListTests.cpp)
    ogc_add_test(offline_ngio_visual_mesh_tests tests/collision/NgioVisualMeshTests.cpp)
    ogc_add_test(offline_compact_placement_tests tests/grass/CompactPlacementTests.cpp)
    ogc_add_test(offline_grass_core_tests tests/grass/PackedInstanceTests.cpp)
    ogc_add_test(offline_nif_block_directory_tests tests/nif/NifBlockDirectoryTests.cpp)
    ogc_add_test(offline_nif_compressed_mesh_data_tests tests/nif/NifCompressedMeshDataTests.cpp)
    ogc_add_test(offline_nif_compressed_mesh_geometry_tests tests/nif/NifCompressedMeshGeometryTests.cpp)
    ogc_add_test(offline_nif_geometry_tests tests/nif/NifGeometryTests.cpp)
    ogc_add_test(offline_base_object_records_tests tests/records/BaseObjectRecordsTests.cpp)
    ogc_add_test(offline_enable_state_graph_tests tests/records/EnableStateGraphTests.cpp)
    ogc_add_test(offline_large_reference_occurrences_tests tests/records/LargeReferenceOccurrencesTests.cpp)
    ogc_add_test(offline_physical_reference_index_tests tests/records/PhysicalReferenceIndexTests.cpp)
    ogc_add_test(offline_winning_record_index_tests tests/records/WinningRecordIndexTests.cpp)
    ogc_add_test(offline_grass_settings_tests tests/settings/GrassSettingsTests.cpp)

    # Parses a generated plugin with the production scanner, so the generator
    # below is not its own judge.
    add_executable(
        offline_land_texture_selection_fixture_v3_parser_tests
        tests/LandTextureSelectionFixtureV3ParserTests.cpp
    )
    target_link_libraries(
        offline_land_texture_selection_fixture_v3_parser_tests
        PRIVATE OfflineGrass::Core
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
