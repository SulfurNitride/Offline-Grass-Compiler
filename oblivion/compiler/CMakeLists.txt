# Oblivion: Grass/*.obgrass. No game plugin loads them yet.
# The version is the one of the release tag oblivion-vVERSION.
project(OfflineGrassOblivion VERSION 1.0.3 LANGUAGES CXX)

ogc_add_program(oblivion_grass_compiler src/Main.cpp OfflineGrass::Gamebryo)
if(BUILD_TESTING)
    ogc_add_test(oblivion_grass_tests tests/OblivionTests.cpp OfflineGrass::Gamebryo)
endif()
