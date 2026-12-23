# Builds the grass compiler of every game. docs/START_HERE.md describes the parts.
cmake_minimum_required(VERSION 3.24)
project(OfflineGrassCompiler LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
# Every program directly in the build folder, with any generator.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}>")

if(WIN32)  # getenv and the like are standard C++
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

include(CTest)
include(cmake/ogc.cmake)
add_subdirectory(core)
add_subdirectory(skyrim)
add_subdirectory(fallout-nv/compiler)
add_subdirectory(oblivion/compiler)
add_subdirectory(fallout4/compiler)
