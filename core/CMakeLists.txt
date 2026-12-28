# What every game shares: plugins, settings, archives, models and collision.
find_package(ZLIB REQUIRED)
find_package(lz4 CONFIG QUIET)

add_library(
    offline_grass_core
    src/records/BaseObjectRecords.cpp
    src/records/EnableStateGraph.cpp
    src/records/GrassRecords.cpp
    src/records/InstalledGame.cpp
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
    src/assets/Ba2AssetSource.cpp
    src/assets/BsaAssetSource.cpp
    src/assets/BsaWriter.cpp
    src/nif/CollisionGeometry.cpp
    src/nif/NifBlockDirectory.cpp
    src/nif/NifCompressedMeshData.cpp
    src/nif/NifCompressedMeshGeometry.cpp
    src/nif/NifGeometry.cpp
    src/nif/OblivionNif.cpp
    src/collision/HavokPackfile.cpp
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
)
add_library(OfflineGrass::Core ALIAS offline_grass_core)
target_compile_features(offline_grass_core PUBLIC cxx_std_20)
target_include_directories(offline_grass_core PUBLIC include)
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

ogc_warnings(offline_grass_core)
if(MSVC)
    target_compile_options(offline_grass_core PUBLIC /fp:strict)
else()
    target_compile_options(offline_grass_core PUBLIC -fno-fast-math -ffp-contract=off)
    # Interval certificates require individual rounded operations. Propagate
    # strict arithmetic to inline consumers and prevent a global -ffast-math
    # link flag from injecting startup code that enables FTZ/DAZ.
    target_link_options(offline_grass_core INTERFACE -fno-fast-math)
endif()

# The compiler of the games that have no grass files of their own: Oblivion,
# Fallout 3 and New Vegas. A game adds its Game.h description and a main().
find_package(Threads REQUIRED)
# Not our code: without our warnings, but with the same strict arithmetic.
add_library(offline_grass_rgbcx STATIC ../third_party/rgbcx/rgbcx.cpp)
target_include_directories(offline_grass_rgbcx SYSTEM PUBLIC ../third_party/rgbcx)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(offline_grass_rgbcx PRIVATE -w -fno-fast-math -ffp-contract=off)
endif()
add_library(offline_grass_meshoptimizer STATIC
    ../third_party/meshoptimizer/simplifier.cpp
    ../third_party/meshoptimizer/allocator.cpp
    ../third_party/meshoptimizer/vcacheoptimizer.cpp
    ../third_party/meshoptimizer/vfetchoptimizer.cpp
)
target_include_directories(offline_grass_meshoptimizer SYSTEM PUBLIC ../third_party/meshoptimizer)
if(NOT MSVC)
    target_compile_options(offline_grass_meshoptimizer PRIVATE -fno-fast-math -ffp-contract=off)
endif()
add_library(
    offline_grass_gamebryo
    src/gamebryo/CacheWriter.cpp
    src/gamebryo/Compiler.cpp
    src/gamebryo/LandLod.cpp
    src/gamebryo/NestedLandLod.cpp
    src/gamebryo/BakeModel.cpp
    src/gamebryo/LodParts.cpp
    src/gamebryo/NestedObjectLod.cpp
    src/gamebryo/NestedTreeLod.cpp
    src/gamebryo/LandTexture.cpp
    src/gamebryo/ObjectLod.cpp
    src/gamebryo/Simplify.cpp
    src/gamebryo/Objects.cpp
    src/gamebryo/Placement.cpp
    src/gamebryo/World.cpp
)
add_library(OfflineGrass::Gamebryo ALIAS offline_grass_gamebryo)
target_link_libraries(offline_grass_gamebryo PUBLIC OfflineGrass::Core Threads::Threads PRIVATE offline_grass_meshoptimizer offline_grass_rgbcx)
target_include_directories(offline_grass_gamebryo SYSTEM PRIVATE ../third_party/bcdec)
if(NOT MSVC)
    target_compile_options(offline_grass_gamebryo PRIVATE -Wall -Wextra -Werror)
endif()

# Development tool: the visual mesh decoder's reading of NIF files, in the same
# columns as tools/nifly-shape-report.
ogc_add_program(offline_visual_shape_report tools/VisualShapeReport.cpp OfflineGrass::Core)

if(BUILD_TESTING)
    ogc_add_test(offline_asset_source_config_tests tests/assets/AssetSourceConfigTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_ba2_asset_source_tests tests/assets/Ba2AssetSourceTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_bsa_writer_tests tests/assets/BsaWriterTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_havok_packfile_tests tests/collision/HavokPackfileTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_ngio_collision_world_tests tests/collision/NgioCollisionWorldTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_ngio_form_list_tests tests/collision/NgioFormListTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_ngio_visual_mesh_tests tests/collision/NgioVisualMeshTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_nif_block_directory_tests tests/nif/NifBlockDirectoryTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_nif_compressed_mesh_data_tests tests/nif/NifCompressedMeshDataTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_nif_compressed_mesh_geometry_tests tests/nif/NifCompressedMeshGeometryTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_base_object_records_tests tests/records/BaseObjectRecordsTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_enable_state_graph_tests tests/records/EnableStateGraphTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_installed_game_tests tests/records/InstalledGameTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_large_reference_occurrences_tests tests/records/LargeReferenceOccurrencesTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_physical_reference_index_tests tests/records/PhysicalReferenceIndexTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_winning_record_index_tests tests/records/WinningRecordIndexTests.cpp OfflineGrass::Core)
    ogc_add_test(offline_grass_settings_tests tests/settings/GrassSettingsTests.cpp OfflineGrass::Core)
endif()
