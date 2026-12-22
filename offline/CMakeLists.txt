cmake_minimum_required(VERSION 3.24)

project(
    OfflineGrassCore
    VERSION 1.2.2
    LANGUAGES CXX
)

include(CTest)
find_package(ZLIB REQUIRED)
find_package(lz4 CONFIG QUIET)
find_package(Zydis CONFIG QUIET)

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
    src/CollisionBvh.cpp
    src/CollisionCapsule.cpp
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
    src/NgioTaskSchedule.cpp
    src/NativeCapsuleRay.cpp
    src/NativeCapsulePlacement.cpp
    src/NifNativeCapsulePlacementDiagnostic.cpp
    src/NifNestedCapsulePlacementDiagnostic.cpp
    src/NativeOwnerRotationBridge.cpp
    src/NativeRefrRotation.cpp
    src/SetRotationNumericBridge.cpp
    src/Json.cpp
    src/NifGeometry.cpp
    src/NifBlockDirectory.cpp
    src/NifCollisionAssetCatalog.cpp
    src/NifCollisionChain.cpp
    src/NifCollisionCellScene.cpp
    src/NifCollisionOwnerAttachment.cpp
    src/NifPrimitiveChainOwnerIdentity.cpp
    src/NifNormalizedOwnerTransformComposition.cpp
    src/NifCollisionReferencePlacement.cpp
    src/NifCollisionReferencePlacementJson.cpp
    src/NifCompressedMeshGeometry.cpp
    src/NifCollisionAssetSelector.cpp
    src/NifSceneGraph.cpp
    src/NgioCollisionSceneQuery.cpp
    src/SceneRejectionReplay.cpp
    src/NgioCollisionWorld.cpp
    src/NgioFormList.cpp
    src/NgioCollisionRay.cpp
    src/NgioCollisionWorldBuild.cpp
    src/NgioVisualMesh.cpp
    src/NgioCollisionConfig.cpp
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
    add_test(
        NAME offline_nif_catalog_placement_reachability
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_nif_catalog_placement_reachability.py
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
        offline_collision_capsule_tests
        tests/CollisionCapsuleTests.cpp
    )
    target_link_libraries(
        offline_collision_capsule_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_collision_capsule_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_collision_capsule_tests
        COMMAND offline_collision_capsule_tests
    )

    add_executable(offline_collision_capsule_probe tests/CollisionCapsuleProbe.cpp)
    target_link_libraries(offline_collision_capsule_probe PRIVATE OfflineGrass::Core)
    target_compile_features(offline_collision_capsule_probe PRIVATE cxx_std_20)
    add_test(
        NAME offline_collision_capsule_exact_distance
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_normalized_capsule_exact_distance.py
            --probe $<TARGET_FILE:offline_collision_capsule_probe>
    )
    set_tests_properties(offline_collision_capsule_exact_distance PROPERTIES TIMEOUT 60)

    add_executable(offline_collision_ray_probe tests/CollisionRayProbe.cpp)
    target_link_libraries(offline_collision_ray_probe PRIVATE OfflineGrass::Core)
    target_compile_features(offline_collision_ray_probe PRIVATE cxx_std_20)
    add_test(
        NAME offline_collision_ray_exact_classification
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_normalized_ray_exact_classification.py
            --probe $<TARGET_FILE:offline_collision_ray_probe>
    )
    set_tests_properties(offline_collision_ray_exact_classification PROPERTIES TIMEOUT 60)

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
    add_test(
        NAME offline_ngio_collision_config_cli_tests
        COMMAND ${CMAKE_COMMAND}
            -DCOMPILER=$<TARGET_FILE:offline_compile_plan>
            -DROOT=${CMAKE_CURRENT_BINARY_DIR}/ngio-collision-config-cli
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/NgioCollisionConfigCliIntegration.cmake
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

    add_test(
        NAME offline_collision_scene_preflight_integration_tests
        COMMAND ${CMAKE_COMMAND}
            -DWRITER=$<TARGET_FILE:offline_collision_scene_preflight_tests>
            -DCOMPILER=$<TARGET_FILE:offline_compile_plan>
            -DSELECTOR=$<TARGET_FILE:offline_nif_collision_asset_select>
            -DROOT=${CMAKE_CURRENT_BINARY_DIR}/collision-scene-preflight-integration
            -DPYTHON=${Python3_EXECUTABLE}
            -DVALIDATOR=${CMAKE_CURRENT_SOURCE_DIR}/../tests/validate_compile_plan_ndjson.py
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

    add_executable(
        offline_set_rotation_numeric_bridge_tests
        tests/SetRotationNumericBridgeTests.cpp
    )
    target_link_libraries(
        offline_set_rotation_numeric_bridge_tests
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_set_rotation_numeric_bridge_tests
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_set_rotation_numeric_bridge_tests
        COMMAND offline_set_rotation_numeric_bridge_tests
    )

    add_executable(
        offline_set_rotation_numeric_bridge_probe
        tests/SetRotationNumericBridgeProbe.cpp
    )
    target_link_libraries(
        offline_set_rotation_numeric_bridge_probe
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_set_rotation_numeric_bridge_probe
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_set_rotation_numeric_bridge_parity
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_set_rotation_numeric_bridge_parity.py
            --probe $<TARGET_FILE:offline_set_rotation_numeric_bridge_probe>
    )

    add_executable(
        offline_set_rotation_numeric_bridge_compare_probe
        tests/SetRotationNumericBridgeCompareProbe.cpp
    )
    target_link_libraries(
        offline_set_rotation_numeric_bridge_compare_probe
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_set_rotation_numeric_bridge_compare_probe
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_set_rotation_numeric_bridge_compare
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_set_rotation_numeric_bridge_compare.py
            --probe $<TARGET_FILE:offline_set_rotation_numeric_bridge_compare_probe>
    )

    add_executable(
        offline_native_owner_rotation_bridge_probe
        tests/NativeOwnerRotationBridgeProbe.cpp
    )
    target_link_libraries(
        offline_native_owner_rotation_bridge_probe
        PRIVATE OfflineGrass::Core
    )
    target_compile_features(
        offline_native_owner_rotation_bridge_probe
        PRIVATE cxx_std_20
    )
    add_test(
        NAME offline_native_owner_rotation_bridge_parity
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_native_owner_rotation_bridge_parity.py
            --probe $<TARGET_FILE:offline_native_owner_rotation_bridge_probe>
    )
    add_test(
        NAME offline_controlled_owner_rotation_m00_contract_tests
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_controlled_owner_rotation_m00.py
    )
endif()

add_executable(
    offline_grass_codec_benchmark
    tools/CodecBenchmark.cpp
)
target_link_libraries(offline_grass_codec_benchmark PRIVATE OfflineGrass::Core)
target_compile_features(offline_grass_codec_benchmark PRIVATE cxx_std_20)

add_executable(offline_collision_capsule_benchmark tools/CollisionCapsuleBenchmark.cpp)
target_link_libraries(offline_collision_capsule_benchmark PRIVATE OfflineGrass::Core)
target_compile_features(offline_collision_capsule_benchmark PRIVATE cxx_std_20)

add_executable(offline_collision_scene_benchmark tools/CollisionSceneBenchmark.cpp)
target_link_libraries(offline_collision_scene_benchmark PRIVATE OfflineGrass::Core)
target_compile_features(offline_collision_scene_benchmark PRIVATE cxx_std_20)

add_executable(offline_collision_scene_workload_benchmark tools/CollisionSceneWorkloadBenchmark.cpp)
target_link_libraries(offline_collision_scene_workload_benchmark PRIVATE OfflineGrass::Core)
target_compile_features(offline_collision_scene_workload_benchmark PRIVATE cxx_std_20)
add_executable(offline_collision_predicate_scene_benchmark tools/CollisionPredicateSceneBenchmark.cpp)
target_link_libraries(offline_collision_predicate_scene_benchmark PRIVATE OfflineGrass::Core)
target_compile_features(offline_collision_predicate_scene_benchmark PRIVATE cxx_std_20)
add_executable(offline_collision_mixed_scene_probe tools/CollisionMixedSceneProbe.cpp)
target_link_libraries(offline_collision_mixed_scene_probe PRIVATE OfflineGrass::Core)
target_compile_features(offline_collision_mixed_scene_probe PRIVATE cxx_std_20)
if(BUILD_TESTING)
    add_test(NAME offline_collision_mixed_scene_reference
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_normalized_mixed_scene_provider_reference.py
            --probe $<TARGET_FILE:offline_collision_mixed_scene_probe>)
    set_tests_properties(offline_collision_mixed_scene_reference PROPERTIES TIMEOUT 60)
    add_test(NAME offline_collision_multi_body_scene_reference
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_normalized_multi_body_scene_reference.py
            --probe $<TARGET_FILE:offline_collision_mixed_scene_probe>)
    set_tests_properties(offline_collision_multi_body_scene_reference PROPERTIES TIMEOUT 60)
    add_test(NAME offline_collision_scene_workload_smoke
        COMMAND offline_collision_scene_workload_benchmark 16 1)
    set_tests_properties(offline_collision_scene_workload_smoke PROPERTIES TIMEOUT 60)
    add_test(NAME offline_collision_scene_workload_reference
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_normalized_scene_workload_reference.py)
    set_tests_properties(offline_collision_scene_workload_reference PROPERTIES TIMEOUT 60)
    add_test(NAME offline_collision_predicate_scene_smoke
        COMMAND offline_collision_predicate_scene_benchmark 8 1)
    set_tests_properties(offline_collision_predicate_scene_smoke PROPERTIES TIMEOUT 60)
    add_test(NAME offline_collision_predicate_scene_reference
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_normalized_predicate_scene_reference.py)
    set_tests_properties(offline_collision_predicate_scene_reference PROPERTIES TIMEOUT 60)
endif()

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

# This is a standalone, offline-only decoder for the bounded
# TES::GetLandTexture interval. It is optional so the ordinary offline core
# remains buildable without the pinned Zydis package; the F-282 validation
# build supplies Zydis 4.1.1 explicitly.
if(TARGET Zydis::Zydis)
    add_library(offline_land_texture_zydis STATIC
        src/GetLandTextureZydis.cpp
    )
    target_compile_features(offline_land_texture_zydis PUBLIC cxx_std_20)
    target_include_directories(
        offline_land_texture_zydis
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(offline_land_texture_zydis PUBLIC Zydis::Zydis)

    add_executable(
        offline_land_texture_zydis_helper
        tools/GetLandTextureZydis.cpp
    )
    target_compile_features(offline_land_texture_zydis_helper PRIVATE cxx_std_20)
    target_link_libraries(
        offline_land_texture_zydis_helper PRIVATE offline_land_texture_zydis
    )

    add_executable(
        offline_land_texture_zydis_tests
        tests/GetLandTextureZydisTests.cpp
    )
    target_compile_features(offline_land_texture_zydis_tests PRIVATE cxx_std_20)
    target_link_libraries(
        offline_land_texture_zydis_tests PRIVATE offline_land_texture_zydis
    )

    if(MSVC)
        target_compile_options(
            offline_land_texture_zydis PRIVATE /W4 /WX /permissive- /EHsc /utf-8
        )
        target_compile_options(
            offline_land_texture_zydis_helper PRIVATE /W4 /WX /permissive- /EHsc /utf-8
        )
        target_compile_options(
            offline_land_texture_zydis_tests PRIVATE /W4 /WX /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(
            offline_land_texture_zydis PRIVATE -Wall -Wextra -Wpedantic -Werror
        )
        target_compile_options(
            offline_land_texture_zydis_helper PRIVATE -Wall -Wextra -Wpedantic -Werror
        )
        target_compile_options(
            offline_land_texture_zydis_tests PRIVATE -Wall -Wextra -Wpedantic -Werror
        )
    endif()
    if(BUILD_TESTING)
        add_test(
            NAME offline_land_texture_zydis_tests
            COMMAND offline_land_texture_zydis_tests
        )
        add_test(
            NAME offline_land_texture_zydis_python_tests
            COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_get_land_texture_zydis_ir.py
        )
    endif()
endif()

# F-283 is a pure-Python, offline PE correspondence audit.  Keep it outside
# the optional Zydis target so the correspondence contract remains testable on
# hosts that do not have the pinned decoder dependency installed.
if(BUILD_TESTING)
    add_test(
        NAME offline_land_texture_pe_correspondence_python_tests
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_get_land_texture_pe_correspondence.py
    )
endif()
