# The two xNVSE plugins (32-bit Windows). The compiler has its own project.
cmake_minimum_required(VERSION 3.25)
project(FnvGrassPlugins VERSION 0.1.0 LANGUAGES CXX)

foreach(plugin GrassOracleFNV GrassCacheFNV)
    if(plugin STREQUAL "GrassOracleFNV")
        add_library(${plugin} SHARED oracle/src/Plugin.cpp)
    else()
        add_library(${plugin} SHARED plugin/src/Plugin.cpp)
    endif()
    target_include_directories(${plugin} PRIVATE shared ../core/include)
    target_compile_options(${plugin} PRIVATE
        -Wno-microsoft-cast /W4 /O2 /Oy- /EHsc /permissive- /std:c++20)
    target_compile_definitions(${plugin} PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
endforeach()
