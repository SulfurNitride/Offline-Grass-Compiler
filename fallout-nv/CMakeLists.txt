# The two xNVSE plugins (32-bit Windows). The compiler has its own project.
cmake_minimum_required(VERSION 3.25)
project(FnvGrassPlugins VERSION 0.1.0 LANGUAGES CXX)

include(../cmake/game_plugins.cmake)
ogc_add_game_plugins(FNV)
