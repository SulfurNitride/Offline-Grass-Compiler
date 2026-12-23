# Fallout 4's F4SE plugins (64-bit Windows), built by scripts/build-fo4-plugins.sh.
cmake_minimum_required(VERSION 3.24)
project(OfflineGrassFallout4 LANGUAGES CXX)

add_library(GrassOracleFO4 SHARED oracle/src/Plugin.cpp)
target_compile_features(GrassOracleFO4 PRIVATE cxx_std_20)
target_compile_options(GrassOracleFO4 PRIVATE /W4 /O2 /EHsc /permissive-)
target_compile_definitions(GrassOracleFO4 PRIVATE
    _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN
    _ALLOW_COMPILER_AND_STL_VERSION_MISMATCH)
set_target_properties(GrassOracleFO4 PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreaded)
