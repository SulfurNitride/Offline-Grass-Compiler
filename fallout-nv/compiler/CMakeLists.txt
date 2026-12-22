# Fallout: New Vegas: Grass/*.fnvgrass for GrassCacheFNV.dll.
# The version is the one of the release tag fnv-vVERSION.
project(OfflineGrassFalloutNV VERSION 1.0.0 LANGUAGES CXX)

ogc_add_program(fnv_grass_compiler src/Main.cpp OfflineGrass::Gamebryo)
# Development tool: compares the reading of the land with a capture.
ogc_add_program(fnv_capture_check tools/CaptureCheck.cpp OfflineGrass::Gamebryo)
target_include_directories(fnv_capture_check PRIVATE src)
if(BUILD_TESTING)
    ogc_add_test(fnv_grass_tests tests/GrassTests.cpp OfflineGrass::Gamebryo)
endif()
