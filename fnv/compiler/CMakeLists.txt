cmake_minimum_required(VERSION 3.24)
project(FnvGrassCompiler LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Plugins, land, archives, models and collision come from the Skyrim compiler.
set(BUILD_TESTING OFF)
add_subdirectory(../../compiler core EXCLUDE_FROM_ALL)

find_package(Threads REQUIRED)
add_library(fnv_grass src/CacheWriter.cpp src/Objects.cpp src/Placement.cpp src/World.cpp)
target_include_directories(fnv_grass PUBLIC src ../shared)
target_link_libraries(fnv_grass PUBLIC OfflineGrass::Core Threads::Threads)
if(NOT MSVC)
    target_compile_options(fnv_grass PRIVATE -Wall -Wextra -Werror)
endif()

add_executable(fnv_grass_compiler src/Main.cpp)
target_link_libraries(fnv_grass_compiler PRIVATE fnv_grass)
if(WIN32)  # paths in any script
    target_sources(fnv_grass_compiler PRIVATE ../../compiler/tools/utf8.manifest)
endif()

add_executable(fnv_capture_check tools/CaptureCheck.cpp)
target_link_libraries(fnv_capture_check PRIVATE fnv_grass)

enable_testing()
add_executable(fnv_grass_tests tests/GrassTests.cpp)
target_link_libraries(fnv_grass_tests PRIVATE fnv_grass)
add_test(NAME fnv_grass_tests COMMAND fnv_grass_tests)
