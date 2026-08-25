cmake_minimum_required(VERSION 3.24)

project(
    OfflineGrassCore
    VERSION 0.2.1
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
    src/Cgid.cpp
    src/CgidFile.cpp
    src/CgidOutputRun.cpp
    src/CollisionBvh.cpp
    src/CollisionAuthoringInventory.cpp
    src/CollisionGeometry.cpp
    src/CollisionScenePreflight.cpp
    src/CompilePlanCli.cpp
    src/EnableStateGraph.cpp
    src/Half.cpp
    src/PackedInstance.cpp
    src/PhysicalReferenceIndex.cpp
    src/PrivateOutput.cpp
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
    src/LargeReferenceAudit.cpp
    src/LargeReferenceAuditJson.cpp
    src/LargeReferenceRuntimeCapture.cpp
    src/LargeReferenceOccurrences.cpp
    src/LoadOrderScanCli.cpp
    src/GrassPlacement.cpp
    src/GrassRandom.cpp
    src/LoadOrder.cpp
    src/LogicalCgidAssembler.cpp
    src/NativeCapsuleRay.cpp
    src/NativeCapsulePlacement.cpp
    src/NativeRefrRotation.cpp
    src/Json.cpp
    src/NifGeometry.cpp
    src/NifBlockDirectory.cpp
    src/NifCollisionAssetCatalog.cpp
    src/NifCollisionChain.cpp
    src/NifCollisionCellScene.cpp
    src/NifCollisionOwnerAttachment.cpp
    src/NifCollisionReferencePlacement.cpp
    src/NifCollisionReferencePlacementJson.cpp
    src/NifCompressedMeshGeometry.cpp
    src/NifCollisionAssetSelector.cpp
    src/NifSceneGraph.cpp
    src/NgioCollisionSceneQuery.cpp
    src/NormalizedCollisionSceneProvider.cpp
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
        PRIVATE /W4 /WX /permissive- /EHsc /utf-8 /fp:strict
    )
else()
    target_compile_options(
        offline_grass_core
        PRIVATE -Wall -Wextra -Wpedantic -Werror -ffp-contract=off
    )
endif()

if(BUILD_TESTING)
    add_executable(
        offline_native_capsule_ray_tests
        tests/NativeCapsuleRayTests.cpp
    )
    target_link_libraries(
        offline_native_capsule_ray_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_native_capsule_ray_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_native_capsule_ray_tests
        COMMAND offline_native_capsule_ray_tests
    )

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

    add_executable(
        offline_large_reference_audit_tests
        tests/LargeReferenceAuditTests.cpp
    )
    target_link_libraries(
        offline_large_reference_audit_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_large_reference_audit_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_large_reference_audit_tests
        COMMAND offline_large_reference_audit_tests
    )

    add_executable(
        offline_large_reference_runtime_capture_tests
        tests/LargeReferenceRuntimeCaptureTests.cpp
    )
    target_link_libraries(
        offline_large_reference_runtime_capture_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_large_reference_runtime_capture_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_large_reference_runtime_capture_tests
        COMMAND offline_large_reference_runtime_capture_tests
    )

    # Invoked by the fixture-generation tests with a generated directory.  It
    # deliberately uses the production scanner, TES4 decoder, and FormIdResolver
    # rather than the generator's structural walker as a legality oracle.
    add_executable(
        offline_large_reference_fixture_parser_tests
        tests/LargeReferenceFixtureParserTests.cpp
    )
    target_link_libraries(
        offline_large_reference_fixture_parser_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_large_reference_fixture_parser_tests
        PRIVATE cxx_std_20
    )

    add_executable(
        offline_load_order_scan_cli_tests
        tests/LoadOrderScanCliTests.cpp
    )
    target_link_libraries(
        offline_load_order_scan_cli_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_load_order_scan_cli_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_load_order_scan_cli_tests
        COMMAND offline_load_order_scan_cli_tests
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
        offline_nif_collision_asset_catalog_tests
        tests/NifCollisionAssetCatalogTests.cpp
    )
    target_link_libraries(
        offline_nif_collision_asset_catalog_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_nif_collision_asset_catalog_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_nif_collision_asset_catalog_tests
        COMMAND offline_nif_collision_asset_catalog_tests
    )

    add_executable(
        offline_nif_collision_asset_selector_tests
        tests/NifCollisionAssetSelectorTests.cpp
    )
    target_link_libraries(
        offline_nif_collision_asset_selector_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_nif_collision_asset_selector_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_nif_collision_asset_selector_tests
        COMMAND offline_nif_collision_asset_selector_tests
    )

    add_executable(
        offline_collision_authoring_inventory_tests
        tests/CollisionAuthoringInventoryTests.cpp
    )
    target_link_libraries(
        offline_collision_authoring_inventory_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_collision_authoring_inventory_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_collision_authoring_inventory_tests
        COMMAND offline_collision_authoring_inventory_tests
    )

    add_executable(
        offline_nif_collision_owner_attachment_tests
        tests/NifCollisionOwnerAttachmentTests.cpp
    )
    target_link_libraries(
        offline_nif_collision_owner_attachment_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_nif_collision_owner_attachment_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_nif_collision_owner_attachment_tests
        COMMAND offline_nif_collision_owner_attachment_tests
    )

    add_executable(
        offline_nif_collision_reference_placement_tests
        tests/NifCollisionReferencePlacementTests.cpp
    )
    target_link_libraries(
        offline_nif_collision_reference_placement_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_nif_collision_reference_placement_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_nif_collision_reference_placement_tests
        COMMAND offline_nif_collision_reference_placement_tests
    )

    add_executable(
        offline_json_tests
        tests/JsonTests.cpp
    )
    target_link_libraries(offline_json_tests PRIVATE OfflineGrass::Core)
    target_compile_features(offline_json_tests PRIVATE cxx_std_20)
    add_test(NAME offline_json_tests COMMAND offline_json_tests)

    add_executable(
        offline_private_output_tests
        tests/PrivateOutputTests.cpp
    )
    target_link_libraries(offline_private_output_tests PRIVATE OfflineGrass::Core)
    target_compile_features(offline_private_output_tests PRIVATE cxx_std_20)
    add_test(
        NAME offline_private_output_tests
        COMMAND offline_private_output_tests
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
        offline_collision_bvh_tests
        tests/CollisionBvhTests.cpp
    )
    target_link_libraries(
        offline_collision_bvh_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_collision_bvh_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_collision_bvh_tests
        COMMAND offline_collision_bvh_tests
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
        offline_normalized_collision_scene_provider_tests
        tests/NormalizedCollisionSceneProviderTests.cpp
    )
    target_link_libraries(
        offline_normalized_collision_scene_provider_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_normalized_collision_scene_provider_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_normalized_collision_scene_provider_tests
        COMMAND offline_normalized_collision_scene_provider_tests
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
        NAME offline_collision_scene_preflight_integration_tests
        COMMAND ${CMAKE_COMMAND}
            -DWRITER=$<TARGET_FILE:offline_collision_scene_preflight_tests>
            -DCOMPILER=$<TARGET_FILE:offline_compile_plan>
            -DROOT=${CMAKE_CURRENT_BINARY_DIR}/collision-scene-preflight-integration
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/CollisionScenePreflightIntegration.cmake
    )

    add_executable(
        offline_collision_scene_preflight_tests
        tests/CollisionScenePreflightTests.cpp
    )
    target_link_libraries(
        offline_collision_scene_preflight_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_collision_scene_preflight_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_collision_scene_preflight_tests
        COMMAND offline_collision_scene_preflight_tests
    )
endif()

add_executable(
    offline_grass_codec_benchmark
    tools/CodecBenchmark.cpp
)
target_link_libraries(offline_grass_codec_benchmark PRIVATE OfflineGrass::Core)
target_compile_features(offline_grass_codec_benchmark PRIVATE cxx_std_20)

add_executable(
    offline_plugin_scan
    tools/PluginScan.cpp
)
target_link_libraries(offline_plugin_scan PRIVATE OfflineGrass::Core)
target_compile_features(offline_plugin_scan PRIVATE cxx_std_20)

add_executable(
    offline_load_order_scan
    tools/LoadOrderScan.cpp
)
target_link_libraries(offline_load_order_scan PRIVATE OfflineGrass::Core)
target_compile_features(offline_load_order_scan PRIVATE cxx_std_20)

add_executable(
    offline_nif_collision_asset_select
    tools/NifCollisionAssetSelect.cpp
)
target_link_libraries(
    offline_nif_collision_asset_select
    PRIVATE OfflineGrass::Core
)
target_compile_features(offline_nif_collision_asset_select PRIVATE cxx_std_20)

if(BUILD_TESTING)
    add_test(
        NAME offline_nif_collision_asset_select_cli_tests
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:offline_nif_collision_asset_select>
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/NifCollisionAssetSelectCliTests.cmake
    )
endif()

add_executable(
    offline_compile_plan
    tools/CompilePlan.cpp
)
target_link_libraries(offline_compile_plan PRIVATE OfflineGrass::Core)
target_compile_features(offline_compile_plan PRIVATE cxx_std_20)

add_executable(
    offline_cgid_inspect
    tools/CgidInspect.cpp
)
target_link_libraries(offline_cgid_inspect PRIVATE OfflineGrass::Core)
target_compile_features(offline_cgid_inspect PRIVATE cxx_std_20)
