# Oblivion: Grass/*.obgrass. No game plugin loads them yet.
project(OfflineGrassOblivion VERSION 0.1.0 LANGUAGES CXX)

ogc_add_program(oblivion_grass_compiler src/Main.cpp OfflineGrass::Gamebryo)
if(BUILD_TESTING)
    ogc_add_test(oblivion_grass_tests tests/OblivionTests.cpp OfflineGrass::Gamebryo)
endif()
