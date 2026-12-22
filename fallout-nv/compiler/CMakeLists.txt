# Fallout: New Vegas: Grass/*.fnvgrass for GrassCacheFNV.dll.
# The version is the one of the release tag fnv-vVERSION.
project(OfflineGrassFalloutNV VERSION 1.0.0 LANGUAGES CXX)

find_package(Threads REQUIRED)
add_library(fnv_grass src/CacheWriter.cpp src/Objects.cpp src/Placement.cpp src/World.cpp)
target_include_directories(fnv_grass PUBLIC src ../shared)
target_link_libraries(fnv_grass PUBLIC OfflineGrass::Core Threads::Threads)
if(NOT MSVC)
    target_compile_options(fnv_grass PRIVATE -Wall -Wextra -Werror)
endif()

ogc_add_program(fnv_grass_compiler src/Main.cpp fnv_grass)
# Development tool: compares the reading of the land with a capture.
ogc_add_program(fnv_capture_check tools/CaptureCheck.cpp fnv_grass)
if(BUILD_TESTING)
    ogc_add_test(fnv_grass_tests tests/GrassTests.cpp fnv_grass)
endif()
