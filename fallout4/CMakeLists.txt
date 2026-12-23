# Fallout 4's F4SE plugins (64-bit Windows), built by scripts/build-fo4-plugins.sh.
cmake_minimum_required(VERSION 3.24)
project(OfflineGrassFallout4 LANGUAGES CXX)

add_library(GrassOracleFO4 SHARED oracle/src/Plugin.cpp)
add_library(GrassCacheFO4 SHARED plugin/src/Plugin.cpp)
foreach(name GrassOracleFO4 GrassCacheFO4)
    target_compile_features(${name} PRIVATE cxx_std_20)
    target_compile_options(${name} PRIVATE /W4 /O2 /EHsc /permissive-)
    target_compile_definitions(${name} PRIVATE
        _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN
        _ALLOW_COMPILER_AND_STL_VERSION_MISMATCH)
    set_target_properties(${name} PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreaded)
endforeach()
