# The two script extender plugins of a game (32-bit Windows): the one that shows
# the grass, and the research one.
function(ogc_add_game_plugins suffix)
    foreach(plugin GrassOracle GrassCache)
        set(name ${plugin}${suffix})
        string(TOLOWER ${plugin} folder)
        string(REPLACE grass "" folder ${folder})
        string(REPLACE cache plugin folder ${folder})
        add_library(${name} SHARED ${folder}/src/Plugin.cpp)
        target_include_directories(${name} PRIVATE shared ../core/include)
        target_compile_options(${name} PRIVATE
            -Wno-microsoft-cast /W4 /O2 /Oy- /EHsc /permissive- /std:c++20)
        target_compile_definitions(${name} PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
    endforeach()
endfunction()
