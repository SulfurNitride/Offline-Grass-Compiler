cmake_minimum_required(VERSION 3.24)

project(
    GrassOracle
    VERSION 0.3.77
    LANGUAGES CXX
)

include(CTest)

find_package(CommonLibSSE CONFIG REQUIRED)
find_package(Zydis CONFIG REQUIRED)

add_commonlibsse_plugin(
    ${PROJECT_NAME}
    NAME "GrassOracle"
    AUTHOR "SulfurNitride"
    MINIMUM_SKSE_VERSION 2.2.6
    COMPATIBLE_RUNTIMES 1.6.1170.0
    SOURCES
        src/Instrumentation.cpp
        src/LandSupplierProbe.cpp
        src/Plugin.cpp
)

target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_20)
target_link_libraries(${PROJECT_NAME} PRIVATE Zydis::Zydis)
if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE bcrypt psapi)
endif()
target_include_directories(${PROJECT_NAME} PRIVATE ../include ../../core/include)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)
target_compile_definitions(
    ${PROJECT_NAME}
    PRIVATE
        GRASS_ORACLE_VERSION="${PROJECT_VERSION}"
        NOMINMAX
        WIN32_LEAN_AND_MEAN
        UNICODE
        _UNICODE
)

if(MSVC)
    target_compile_options(
        ${PROJECT_NAME}
        PRIVATE
            /W4
            /permissive-
            /EHsc
            /utf-8
            /Zc:preprocessor
            /Zc:__cplusplus
    )
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()

set(MOD_STAGE "${CMAKE_BINARY_DIR}/package")
set(MOD_PLUGIN_DIR "${MOD_STAGE}/SKSE/Plugins")
set(MOD_ARCHIVE "${CMAKE_BINARY_DIR}/${PROJECT_NAME}-${PROJECT_VERSION}.zip")

add_custom_command(
    TARGET ${PROJECT_NAME}
    POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${MOD_PLUGIN_DIR}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:${PROJECT_NAME}>"
            "${MOD_PLUGIN_DIR}/$<TARGET_FILE_NAME:${PROJECT_NAME}>"
    VERBATIM
)

add_custom_target(
    package_mod
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${MOD_ARCHIVE}"
    COMMAND "${CMAKE_COMMAND}" -E tar cf "${MOD_ARCHIVE}" --format=zip -- SKSE
    WORKING_DIRECTORY "${MOD_STAGE}"
    BYPRODUCTS "${MOD_ARCHIVE}"
    DEPENDS ${PROJECT_NAME}
    COMMENT "Creating ${PROJECT_NAME}-${PROJECT_VERSION}.zip"
    VERBATIM
)

if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)

    add_test(
        NAME grass_oracle_land_supplier_v1_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_land_supplier_v1.py
    )

    add_test(
        NAME grass_oracle_land_supplier_loaded_reference_v1_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_land_supplier_loaded_reference_v1.py
    )
endif()
