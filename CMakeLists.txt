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
        src/CollisionProbe.cpp
        src/CollisionProbeContract.cpp
        src/Instrumentation.cpp
        src/LandTextureSelectionProbeV6.cpp
        src/LandTextureSelectionProbeV7.cpp
        src/LandTextureSelectionProbeV8.cpp
        src/LandSupplierProbe.cpp
        src/LoadedCodeAttestationContract.cpp
        src/NestedLandTextureProvenance.cpp
        src/NestedLandTextureContentProvenance.cpp
        src/LargeReferenceRuntimeCapture.cpp
        src/Plugin.cpp
        src/RefrTransform.cpp
        src/RefrTransformControlFlow.cpp
        src/RefrTransformLeafRange.cpp
        src/RestorableContextHook.cpp
        src/OwnerThreadVehObserver.cpp
        src/OwnerThreadVehObserverWindows.cpp
        src/BSModelDBDemand.cpp
)

target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_20)
target_link_libraries(${PROJECT_NAME} PRIVATE Zydis::Zydis)
if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE bcrypt psapi)
endif()
target_include_directories(${PROJECT_NAME} PRIVATE offline/include)
target_sources(${PROJECT_NAME} PRIVATE offline/src/LargeReferenceRuntimeCapture.cpp)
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

# These project-owned PEs are buildable in validation and production trees,
# but are never part of the plugin/package and are only launched by the
# explicitly gated Proton experiment runner.
if(WIN32)
    add_executable(
        ogc_mapped_image_identity_probe_a
        tests/mapped_image_identity_probe.cpp
    )
    target_compile_features(ogc_mapped_image_identity_probe_a PRIVATE cxx_std_20)
    target_compile_definitions(
        ogc_mapped_image_identity_probe_a
        PRIVATE OGC_FIXTURE_VARIANT=1 NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE
    )
    target_link_libraries(ogc_mapped_image_identity_probe_a PRIVATE bcrypt psapi)
    target_compile_options(
        ogc_mapped_image_identity_probe_a PRIVATE /W4 /WX /permissive- /EHsc /utf-8
    )
    set_property(TARGET ogc_mapped_image_identity_probe_a PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")

    add_executable(
        ogc_mapped_image_identity_probe_b
        tests/mapped_image_identity_probe.cpp
    )
    target_compile_features(ogc_mapped_image_identity_probe_b PRIVATE cxx_std_20)
    target_compile_definitions(
        ogc_mapped_image_identity_probe_b
        PRIVATE OGC_FIXTURE_VARIANT=2 NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE
    )
    target_link_libraries(ogc_mapped_image_identity_probe_b PRIVATE bcrypt psapi)
    target_compile_options(
        ogc_mapped_image_identity_probe_b PRIVATE /W4 /WX /permissive- /EHsc /utf-8
    )
    set_property(TARGET ogc_mapped_image_identity_probe_b PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
endif()

if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)

    add_test(
        NAME grass_oracle_refr_transform_summarizer_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_summarize_refr_transform_capture.py
    )

    add_test(
        NAME grass_oracle_refr_transform_runner_containment_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_refr_transform_runner_containment.py
    )

    add_test(
        NAME grass_oracle_large_reference_runtime_capture_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_large_ref_runtime_capture.py
    )

    add_test(
        NAME grass_oracle_large_reference_root_census_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_large_ref_root_census.py
    )

    add_test(
        NAME grass_oracle_large_reference_cmdline_shape_refusal_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_large_ref_cmdline_shape_refusal.py
    )

    add_test(
        NAME grass_oracle_mapped_image_identity_contract_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_mapped_image_identity.py
    )

    add_test(
        NAME grass_oracle_land_texture_selection_v2_native_staging_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_land_texture_selection_v2_native_staging.py
    )

    add_test(
        NAME grass_oracle_land_texture_selection_v3_differential_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_land_texture_selection_v3.py
    )

    add_test(
        NAME grass_oracle_land_texture_selection_v3_provenance_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_land_texture_selection_v3_provenance.py
    )

    add_test(
        NAME grass_oracle_land_texture_selection_v5_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_land_texture_selection_v5.py
    )

    add_test(
        NAME grass_oracle_land_texture_selection_v6_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_land_texture_selection_v6.py
    )

    add_test(
        NAME grass_oracle_land_texture_selection_v7_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_land_texture_selection_v7.py
    )

    add_test(
        NAME grass_oracle_loaded_code_attestation_v8_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_loaded_code_attestation_v8.py
    )

    add_test(
        NAME grass_oracle_loaded_code_attestation_runner_tests
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_SOURCE_DIR}/tests/test_loaded_code_attestation_runner.py
    )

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

    add_executable(
        grass_oracle_loaded_code_attestation_contract_tests
        src/LoadedCodeAttestationContract.cpp
        tests/LoadedCodeAttestationContractTests.cpp
    )
    target_compile_features(
        grass_oracle_loaded_code_attestation_contract_tests PRIVATE cxx_std_20
    )
    target_include_directories(
        grass_oracle_loaded_code_attestation_contract_tests PRIVATE src
    )
    if(MSVC)
        target_compile_options(
            grass_oracle_loaded_code_attestation_contract_tests
            PRIVATE /W4 /WX /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(
            grass_oracle_loaded_code_attestation_contract_tests
            PRIVATE -Wall -Wextra -Wpedantic -Werror
        )
    endif()
    add_test(
        NAME grass_oracle_loaded_code_attestation_contract_tests
        COMMAND grass_oracle_loaded_code_attestation_contract_tests
    )

    add_executable(
        grass_oracle_nested_land_texture_provenance_tests
        src/NestedLandTextureProvenance.cpp
        tests/NestedLandTextureProvenanceTests.cpp
    )
    target_compile_features(
        grass_oracle_nested_land_texture_provenance_tests
        PRIVATE cxx_std_20
    )
    target_include_directories(
        grass_oracle_nested_land_texture_provenance_tests
        PRIVATE src
    )
    if(MSVC)
        target_compile_options(
            grass_oracle_nested_land_texture_provenance_tests
            PRIVATE /W4 /WX /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(
            grass_oracle_nested_land_texture_provenance_tests
            PRIVATE -Wall -Wextra -Wpedantic -Werror
        )
    endif()
    add_test(
        NAME grass_oracle_nested_land_texture_provenance_tests
        COMMAND grass_oracle_nested_land_texture_provenance_tests
    )

    add_executable(
        grass_oracle_nested_land_texture_content_provenance_tests
        src/NestedLandTextureContentProvenance.cpp
        tests/NestedLandTextureContentProvenanceTests.cpp
    )
    target_compile_features(
        grass_oracle_nested_land_texture_content_provenance_tests PRIVATE cxx_std_20
    )
    target_include_directories(
        grass_oracle_nested_land_texture_content_provenance_tests PRIVATE src
    )
    if(MSVC)
        target_compile_options(
            grass_oracle_nested_land_texture_content_provenance_tests
            PRIVATE /W4 /WX /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(
            grass_oracle_nested_land_texture_content_provenance_tests
            PRIVATE -Wall -Wextra -Wpedantic -Werror
        )
    endif()
    add_test(
        NAME grass_oracle_nested_land_texture_content_provenance_tests
        COMMAND grass_oracle_nested_land_texture_content_provenance_tests
    )

    add_executable(
        grass_oracle_refr_transform_control_flow_tests
        src/RefrTransformControlFlow.cpp
        src/RefrTransformLeafRange.cpp
        tests/RefrTransformControlFlowTests.cpp
    )
    target_compile_features(
        grass_oracle_refr_transform_control_flow_tests
        PRIVATE cxx_std_20
    )
    target_include_directories(
        grass_oracle_refr_transform_control_flow_tests
        PRIVATE src
    )
    target_link_libraries(
        grass_oracle_refr_transform_control_flow_tests
        PRIVATE Zydis::Zydis
    )
    if(MSVC)
        target_compile_options(
            grass_oracle_refr_transform_control_flow_tests
            PRIVATE /W4 /WX /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(
            grass_oracle_refr_transform_control_flow_tests
            PRIVATE -Wall -Wextra -Wpedantic -Werror
        )
    endif()
    add_test(
        NAME grass_oracle_refr_transform_control_flow_tests
        COMMAND grass_oracle_refr_transform_control_flow_tests
    )

    add_executable(
        grass_oracle_collision_probe_contract_tests
        src/CollisionProbeContract.cpp
        tests/CollisionProbeContractTests.cpp
    )
    target_compile_features(
        grass_oracle_collision_probe_contract_tests
        PRIVATE cxx_std_20
    )
    target_include_directories(
        grass_oracle_collision_probe_contract_tests
        PRIVATE src
    )
    if(MSVC)
        target_compile_options(
            grass_oracle_collision_probe_contract_tests
            PRIVATE /W4 /WX /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(
            grass_oracle_collision_probe_contract_tests
            PRIVATE -Wall -Wextra -Wpedantic -Werror
        )
    endif()
    add_test(
        NAME grass_oracle_collision_probe_contract_tests
        COMMAND grass_oracle_collision_probe_contract_tests
    )

    add_executable(
        grass_oracle_restorable_context_hook_tests
        src/RestorableContextHook.cpp
        tests/RestorableContextHookTests.cpp
    )
    target_compile_features(
        grass_oracle_restorable_context_hook_tests
        PRIVATE cxx_std_20
    )
    target_include_directories(
        grass_oracle_restorable_context_hook_tests
        PRIVATE src
    )
    target_compile_definitions(
        grass_oracle_restorable_context_hook_tests
        PRIVATE
            NOMINMAX
            WIN32_LEAN_AND_MEAN
            GRASS_ORACLE_RESTORABLE_CONTEXT_CORE_ONLY
    )
    target_link_libraries(
        grass_oracle_restorable_context_hook_tests
        PRIVATE Zydis::Zydis
    )
    if(MSVC)
        target_compile_options(
            grass_oracle_restorable_context_hook_tests
            PRIVATE /W4 /WX /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(
            grass_oracle_restorable_context_hook_tests
            PRIVATE -Wall -Wextra -Wpedantic -Werror
        )
    endif()
    add_test(
        NAME grass_oracle_restorable_context_hook_tests
        COMMAND grass_oracle_restorable_context_hook_tests
    )

    add_executable(
        grass_oracle_owner_thread_veh_tests
        src/OwnerThreadVehObserver.cpp
        tests/OwnerThreadVehObserverTests.cpp
    )
    target_compile_features(
        grass_oracle_owner_thread_veh_tests
        PRIVATE cxx_std_20
    )
    target_include_directories(
        grass_oracle_owner_thread_veh_tests
        PRIVATE src
    )
    if(MSVC)
        target_compile_options(
            grass_oracle_owner_thread_veh_tests
            PRIVATE /W4 /WX /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(
            grass_oracle_owner_thread_veh_tests
            PRIVATE -Wall -Wextra -Wpedantic -Werror
        )
    endif()
    add_test(
        NAME grass_oracle_owner_thread_veh_tests
        COMMAND grass_oracle_owner_thread_veh_tests
    )

    if(WIN32)
        find_program(
            LLVM_ML_EXECUTABLE
            NAMES llvm-ml-18 llvm-ml
            REQUIRED
        )
        set(OWNER_THREAD_VEH_FIXTURE_OBJECT
            "${CMAKE_CURRENT_BINARY_DIR}/OwnerThreadVehFixture.obj")
        add_custom_command(
            OUTPUT "${OWNER_THREAD_VEH_FIXTURE_OBJECT}"
            COMMAND "${LLVM_ML_EXECUTABLE}"
                    /c
                    "/Fo${OWNER_THREAD_VEH_FIXTURE_OBJECT}"
                    -m64
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/OwnerThreadVehFixture.asm"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/OwnerThreadVehFixture.asm"
            VERBATIM
        )
        set_source_files_properties(
            "${OWNER_THREAD_VEH_FIXTURE_OBJECT}"
            PROPERTIES
                GENERATED TRUE
                EXTERNAL_OBJECT TRUE
        )
        add_executable(
            grass_oracle_owner_thread_veh_fixture_tests
            src/OwnerThreadVehObserver.cpp
            src/OwnerThreadVehObserverWindows.cpp
            tests/OwnerThreadVehFixtureTests.cpp
            "${OWNER_THREAD_VEH_FIXTURE_OBJECT}"
        )
        target_compile_features(
            grass_oracle_owner_thread_veh_fixture_tests
            PRIVATE cxx_std_20
        )
        target_include_directories(
            grass_oracle_owner_thread_veh_fixture_tests
            PRIVATE src
        )
        target_compile_definitions(
            grass_oracle_owner_thread_veh_fixture_tests
            PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN
        )
        target_compile_options(
            grass_oracle_owner_thread_veh_fixture_tests
            PRIVATE /W4 /WX /permissive- /EHsc /utf-8
        )
        add_test(
            NAME grass_oracle_owner_thread_veh_fixture_tests
            COMMAND grass_oracle_owner_thread_veh_fixture_tests
        )
    endif()
endif()
