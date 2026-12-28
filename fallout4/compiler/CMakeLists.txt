# Fallout 4: the grass compiler. The version is the one of the release tag fo4-vVERSION.
project(OfflineGrassFallout4Compiler VERSION 0.1.0 LANGUAGES CXX)

# The half floats, terrain and slope code are the ones Skyrim uses.
add_library(offline_grass_fallout4 src/Cell.cpp src/GrassFile.cpp src/GrassModel.cpp src/DistantWater.cpp src/LandLod.cpp
    src/LodModel.cpp src/Material.cpp src/ObjectLod.cpp src/Placement.cpp src/Settlement.cpp src/TileNif.cpp)
add_library(OfflineGrass::Fallout4 ALIAS offline_grass_fallout4)
target_include_directories(offline_grass_fallout4 PUBLIC include)
target_link_libraries(offline_grass_fallout4 PUBLIC OfflineGrass::Skyrim OfflineGrass::Gamebryo)
ogc_warnings(offline_grass_fallout4)

ogc_add_program(fo4_grass_compiler src/Main.cpp OfflineGrass::Fallout4)

# Development tool: checks the placement against a recording of the game.
ogc_add_program(fo4_replay tools/Replay.cpp OfflineGrass::Fallout4)

if(BUILD_TESTING)
    ogc_add_test(fo4_grass_file_tests tests/GrassFileTests.cpp OfflineGrass::Fallout4)
    ogc_add_test(fo4_lod_tests tests/LodTests.cpp OfflineGrass::Fallout4)
    ogc_add_test(fo4_settlement_tests tests/SettlementTests.cpp OfflineGrass::Fallout4)
    ogc_add_test(fo4_placement_tests tests/PlacementTests.cpp OfflineGrass::Fallout4)
endif()
