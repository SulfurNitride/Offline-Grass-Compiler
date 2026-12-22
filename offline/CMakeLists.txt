cmake_minimum_required(VERSION 3.24)

project(
    OfflineGrassCore
    VERSION 1.2.2
    LANGUAGES CXX
)

include(CTest)
find_package(ZLIB REQUIRED)
find_package(lz4 CONFIG QUIET)

add_library(
    offline_grass_core
    src/AssetProvider.cpp
    src/AssetSourceConfig.cpp
    src/BaseObjectRecords.cpp
    src/BsaAssetSource.cpp
    src/BaseLandCompiler.cpp
    src/CompactPlacement.cpp
    src/Cgid.cpp
    src/CgidFile.cpp
    src/CgidOutputRun.cpp
    src/CollisionGeometry.cpp
    src/CompilePlanCli.cpp
    src/EnableStateGraph.cpp
    src/Half.cpp
    src/PackedInstance.cpp
    src/PhysicalReferenceIndex.cpp
    src/PlacedReferenceRecords.cpp
    src/PluginScanner.cpp
    src/RecordReader.cpp
    src/GrassRecords.cpp
    src/GrassGeometryCatalog.cpp
    src/GrassSettings.cpp
    src/GrassCacheFilename.cpp
    src/LandscapeGrass.cpp
    src/LandscapeRecords.cpp
    src/LandscapeSurface.cpp
    src/LargeReferenceOccurrences.cpp
    src/GrassPlacement.cpp
    src/GrassRandom.cpp
    src/LoadOrder.cpp
    src/LogicalCgidAssembler.cpp
    src/NgioTaskSchedule.cpp
    src/NativeRefrRotation.cpp
    src/NifGeometry.cpp
    src/NifBlockDirectory.cpp
    src/NifCollisionChain.cpp
    src/NifCompressedMeshGeometry.cpp
    src/NifSceneGraph.cpp
    src/NgioCollisionSceneQuery.cpp
    src/ImprovedAudit.cpp
    src/NgioCollisionWorld.cpp
    src/NgioFormList.cpp
    src/NgioCollisionRay.cpp
    src/NgioCollisionWorldBuild.cpp
    src/NgioVisualMesh.cpp
    src/NgioCollisionConfig.cpp
    src/WorldspaceRecords.cpp
    src/WinningRecordIndex.cpp
)
add_library(OfflineGrass::Core ALIAS offline_grass_core)

target_compile_features(offline_grass_core PUBLIC cxx_std_20)
target_compile_definitions(
    offline_grass_core
    PUBLIC OGC_VERSION="${PROJECT_VERSION}"
)
target_link_libraries(offline_grass_core PUBLIC ZLIB::ZLIB)
if(TARGET lz4::lz4)
    target_link_libraries(offline_grass_core PRIVATE lz4::lz4)
    target_compile_definitions(offline_grass_core PRIVATE OGC_HAVE_LZ4_FRAME=1)
elseif(TARGET LZ4::lz4)
    target_link_libraries(offline_grass_core PRIVATE LZ4::lz4)
    target_compile_definitions(offline_grass_core PRIVATE OGC_HAVE_LZ4_FRAME=1)
endif()
target_include_directories(
    offline_grass_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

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

if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)

    add_executable(
        offline_large_reference_occurrences_tests
        tests/LargeReferenceOccurrencesTests.cpp
    )
    target_link_libraries(
        offline_large_reference_occurrences_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_large_reference_occurrences_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_large_reference_occurrences_tests
        COMMAND offline_large_reference_occurrences_tests
    )

    # Invoked by the fixture-generation tests with a generated directory.  It
    # deliberately uses the production scanner, TES4 decoder, and FormIdResolver
    # rather than the generator's structural walker as a legality oracle.

    add_executable(
        offline_land_texture_selection_fixture_v3_parser_tests
        tests/LandTextureSelectionFixtureV3ParserTests.cpp
    )
    target_link_libraries(
        offline_land_texture_selection_fixture_v3_parser_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_land_texture_selection_fixture_v3_parser_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_land_texture_selection_fixture_v3_round_trip
        COMMAND ${CMAKE_COMMAND}
            -DPYTHON=${Python3_EXECUTABLE}
            -DGENERATOR=${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_land_texture_selection_fixture_v3.py
            -DPARSER=$<TARGET_FILE:offline_land_texture_selection_fixture_v3_parser_tests>
            -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/land_texture_selection_fixture_v3_test
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/LandTextureSelectionFixtureV3Integration.cmake
    )

    add_executable(
        offline_physical_reference_index_tests
        tests/PhysicalReferenceIndexTests.cpp
    )
    target_link_libraries(
        offline_physical_reference_index_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_physical_reference_index_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_physical_reference_index_tests
        COMMAND offline_physical_reference_index_tests
    )

    add_executable(
        offline_nif_block_directory_tests
        tests/NifBlockDirectoryTests.cpp
    )
    target_link_libraries(
        offline_nif_block_directory_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_nif_block_directory_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_nif_block_directory_tests
        COMMAND offline_nif_block_directory_tests
    )

    add_executable(
        offline_nif_scene_graph_tests
        tests/NifSceneGraphTests.cpp
    )
    target_link_libraries(
        offline_nif_scene_graph_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_nif_scene_graph_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_nif_scene_graph_tests
        COMMAND offline_nif_scene_graph_tests
    )

    add_executable(
        offline_nif_collision_chain_tests
        tests/NifCollisionChainTests.cpp
    )
    # The chain fixture target also covers the additive exact direct-primitive
    # leaves; keeping it beside the dominant MOPP tests preserves one CTest
    # regression boundary for both parsers.
    target_link_libraries(
        offline_nif_collision_chain_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_nif_collision_chain_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_nif_collision_chain_tests
        COMMAND offline_nif_collision_chain_tests
    )

    add_executable(
        offline_nif_compressed_mesh_geometry_tests
        tests/NifCompressedMeshGeometryTests.cpp
    )
    target_link_libraries(
        offline_nif_compressed_mesh_geometry_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_nif_compressed_mesh_geometry_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_nif_compressed_mesh_geometry_tests
        COMMAND offline_nif_compressed_mesh_geometry_tests
    )

    add_executable(
        offline_enable_state_graph_tests
        tests/EnableStateGraphTests.cpp
    )
    target_link_libraries(
        offline_enable_state_graph_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_enable_state_graph_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_enable_state_graph_tests
        COMMAND offline_enable_state_graph_tests
    )

    add_executable(
        offline_winning_record_index_tests
        tests/WinningRecordIndexTests.cpp
    )
    target_link_libraries(
        offline_winning_record_index_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_winning_record_index_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_winning_record_index_tests
        COMMAND offline_winning_record_index_tests
    )

    add_executable(
        offline_base_object_records_tests
        tests/BaseObjectRecordsTests.cpp
    )
    target_link_libraries(
        offline_base_object_records_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_base_object_records_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_base_object_records_tests
        COMMAND offline_base_object_records_tests
    )

    add_executable(
        offline_compact_placement_tests
        tests/CompactPlacementTests.cpp
    )
    target_link_libraries(offline_compact_placement_tests PRIVATE OfflineGrass::Core)
    target_compile_features(offline_compact_placement_tests PRIVATE cxx_std_20)
    add_test(NAME offline_compact_placement_tests COMMAND offline_compact_placement_tests)

    add_executable(
        offline_grass_core_tests
        tests/PackedInstanceTests.cpp
    )
    target_link_libraries(offline_grass_core_tests PRIVATE OfflineGrass::Core)
    target_compile_features(offline_grass_core_tests PRIVATE cxx_std_20)
    add_test(NAME offline_grass_core_tests COMMAND offline_grass_core_tests)

    add_executable(
        offline_grass_settings_tests
        tests/GrassSettingsTests.cpp
    )
    target_link_libraries(
        offline_grass_settings_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(offline_grass_settings_tests PRIVATE cxx_std_20)
    add_test(
        NAME offline_grass_settings_tests
        COMMAND offline_grass_settings_tests
    )

    add_executable(
        offline_nif_geometry_tests
        tests/NifGeometryTests.cpp
    )
    target_link_libraries(
        offline_nif_geometry_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(offline_nif_geometry_tests PRIVATE cxx_std_20)
    add_test(
        NAME offline_nif_geometry_tests
        COMMAND offline_nif_geometry_tests
    )

    add_executable(
        offline_ngio_collision_scene_query_tests
        tests/NgioCollisionSceneQueryTests.cpp
    )
    target_link_libraries(
        offline_ngio_collision_scene_query_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_ngio_collision_scene_query_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_ngio_collision_scene_query_tests
        COMMAND offline_ngio_collision_scene_query_tests
    )

    add_executable(
        offline_ngio_visual_mesh_tests
        tests/NgioVisualMeshTests.cpp
    )
    target_link_libraries(
        offline_ngio_visual_mesh_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_ngio_visual_mesh_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_ngio_visual_mesh_tests
        COMMAND offline_ngio_visual_mesh_tests
    )

    add_executable(
        offline_ngio_collision_world_tests
        tests/NgioCollisionWorldTests.cpp
    )
    target_link_libraries(
        offline_ngio_collision_world_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_ngio_collision_world_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_ngio_collision_world_tests
        COMMAND offline_ngio_collision_world_tests
    )

    add_executable(
        offline_ngio_form_list_tests
        tests/NgioFormListTests.cpp
    )
    target_link_libraries(
        offline_ngio_form_list_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_ngio_form_list_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_ngio_form_list_tests
        COMMAND offline_ngio_form_list_tests
    )

    add_executable(
        offline_ngio_collision_config_tests
        tests/NgioCollisionConfigTests.cpp
    )
    target_link_libraries(
        offline_ngio_collision_config_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_ngio_collision_config_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_ngio_collision_config_tests
        COMMAND offline_ngio_collision_config_tests
    )

    add_executable(
        offline_asset_source_config_tests
        tests/AssetSourceConfigTests.cpp
    )
    target_link_libraries(
        offline_asset_source_config_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_asset_source_config_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_asset_source_config_tests
        COMMAND offline_asset_source_config_tests
    )

    add_executable(
        offline_cgid_output_run_tests
        tests/CgidOutputRunTests.cpp
    )
    target_link_libraries(
        offline_cgid_output_run_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_cgid_output_run_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_cgid_output_run_tests
        COMMAND offline_cgid_output_run_tests
    )

    add_executable(
        offline_compile_plan_cli_tests
        tests/CompilePlanCliTests.cpp
    )
    target_link_libraries(
        offline_compile_plan_cli_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_compile_plan_cli_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_compile_plan_cli_tests
        COMMAND offline_compile_plan_cli_tests
    )

    add_test(
        NAME offline_compile_plan_publication_gate_integration
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/CompilePlanPublicationGateIntegration.py
            --compiler $<TARGET_FILE:offline_compile_plan>
            --repository ${CMAKE_CURRENT_SOURCE_DIR}/..
    )

    add_test(
        NAME offline_land_supplier_capture_tests
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_land_supplier_v1.py
    )

    add_test(
        NAME offline_land_supplier_loaded_reference_tests
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_land_supplier_loaded_reference_v1.py
    )

endif()

add_executable(
    offline_plugin_scan
    tools/PluginScan.cpp
)
target_link_libraries(offline_plugin_scan PRIVATE OfflineGrass::Core)
target_compile_features(offline_plugin_scan PRIVATE cxx_std_20)

# Research: the visual-mesh decoder's reading of NIF files, in the same
# columns as research/tools/nifly-shape-report, for a cross-check.
add_executable(
    offline_visual_shape_report
    tools/VisualShapeReport.cpp
)
target_link_libraries(
    offline_visual_shape_report
    PRIVATE OfflineGrass::Core
)
target_compile_features(offline_visual_shape_report PRIVATE cxx_std_20)

add_executable(
    offline_compile_plan
    tools/CompilePlan.cpp
)
target_link_libraries(offline_compile_plan PRIVATE OfflineGrass::Core)
if(WIN32)
    target_sources(offline_compile_plan PRIVATE tools/utf8.manifest)
endif()
target_compile_features(offline_compile_plan PRIVATE cxx_std_20)

add_executable(
    offline_cgid_inspect
    tools/CgidInspect.cpp
)
target_link_libraries(offline_cgid_inspect PRIVATE OfflineGrass::Core)
target_compile_features(offline_cgid_inspect PRIVATE cxx_std_20)

add_executable(
    offline_cgid_corpus_compare
    tools/CgidCorpusCompare.cpp
)
target_link_libraries(offline_cgid_corpus_compare PRIVATE OfflineGrass::Core)
target_compile_features(offline_cgid_corpus_compare PRIVATE cxx_std_20)
