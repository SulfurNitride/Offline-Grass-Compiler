if(NOT DEFINED CLI)
    message(FATAL_ERROR "CLI test requires -DCLI=<target>")
endif()

execute_process(
    COMMAND "${CLI}" --help
    RESULT_VARIABLE help_result
    OUTPUT_VARIABLE help_output
    ERROR_VARIABLE help_error)
if(NOT help_result EQUAL 0)
    message(FATAL_ERROR "--help failed: ${help_error}")
endif()
if(NOT help_output MATCHES "--private-reference-placement-manifest")
    message(FATAL_ERROR "--help omitted the placement manifest option")
endif()
if(NOT help_output MATCHES "--catalog-only")
    message(FATAL_ERROR "--help omitted the bounded catalog-only diagnostic option")
endif()
if(NOT help_output MATCHES "--nested-capsule-placement-diagnostic")
    message(FATAL_ERROR "--help omitted the nested capsule diagnostic option")
endif()

execute_process(
    COMMAND "${CLI}" --version
    RESULT_VARIABLE version_result
    OUTPUT_VARIABLE version_output
    ERROR_VARIABLE version_error)
if(NOT version_result EQUAL 0)
    message(FATAL_ERROR "--version failed: ${version_error}")
endif()
if(NOT version_output MATCHES "OfflineGrassCore")
    message(FATAL_ERROR "--version omitted the product version")
endif()

execute_process(
    COMMAND "${CLI}" --catalog-only --help
    RESULT_VARIABLE catalog_help_result
    OUTPUT_VARIABLE catalog_help_output
    ERROR_VARIABLE catalog_help_error)
if(NOT catalog_help_result EQUAL 0)
    message(FATAL_ERROR "standalone --catalog-only --help failed: ${catalog_help_error}")
endif()
if(NOT catalog_help_output MATCHES "--catalog-only")
    message(FATAL_ERROR "standalone --catalog-only --help omitted the option")
endif()

function(check_catalog_only_private_conflict label option_name equals expected)
    set(output_path "${CMAKE_CURRENT_BINARY_DIR}/ogc-catalog-only-${label}.jsonl")
    file(REMOVE "${output_path}")
    if(equals)
        set(private_option "--${option_name}=${output_path}")
        execute_process(
            COMMAND "${CLI}" --catalog-only "${private_option}"
            RESULT_VARIABLE conflict_result
            OUTPUT_VARIABLE conflict_output
            ERROR_VARIABLE conflict_error)
    else()
        execute_process(
            COMMAND "${CLI}" --catalog-only "--${option_name}" "${output_path}"
            RESULT_VARIABLE conflict_result
            OUTPUT_VARIABLE conflict_output
            ERROR_VARIABLE conflict_error)
    endif()
    if(conflict_result EQUAL 0)
        message(FATAL_ERROR "catalog-only accepted incompatible ${option_name}")
    endif()
    if(NOT conflict_error MATCHES "${expected}")
        message(FATAL_ERROR
            "catalog-only/${option_name} produced the wrong error: ${conflict_error}")
    endif()
    if(NOT conflict_output STREQUAL "")
        message(FATAL_ERROR "catalog-only/${option_name} unexpectedly wrote stdout")
    endif()
    if(EXISTS "${output_path}")
        message(FATAL_ERROR
            "catalog-only/${option_name} unexpectedly created a private output")
    endif()
endfunction()

check_catalog_only_private_conflict(
    legacy-separated private-manifest FALSE
    "--catalog-only cannot be combined with --private-manifest")
check_catalog_only_private_conflict(
    legacy-equals private-manifest TRUE
    "--catalog-only cannot be combined with --private-manifest")
check_catalog_only_private_conflict(
    reference-separated private-reference-manifest FALSE
    "--catalog-only cannot be combined with --private-reference-manifest")
check_catalog_only_private_conflict(
    reference-equals private-reference-manifest TRUE
    "--catalog-only cannot be combined with --private-reference-manifest")
check_catalog_only_private_conflict(
    placement-separated private-reference-placement-manifest FALSE
    "--catalog-only cannot be combined with --private-reference-placement-manifest")
check_catalog_only_private_conflict(
    placement-equals private-reference-placement-manifest TRUE
    "--catalog-only cannot be combined with --private-reference-placement-manifest")

execute_process(
    COMMAND "${CLI}" --private-reference-placement-manifest
    RESULT_VARIABLE missing_result)
if(missing_result EQUAL 0)
    message(FATAL_ERROR "missing placement manifest path was accepted")
endif()

execute_process(
    COMMAND "${CLI}"
        --private-reference-placement-manifest /tmp/ogc-placement-a.jsonl
        --private-reference-placement-manifest /tmp/ogc-placement-b.jsonl
    RESULT_VARIABLE duplicate_result)
if(duplicate_result EQUAL 0)
    message(FATAL_ERROR "duplicate placement manifest option was accepted")
endif()

set(alias_path "${CMAKE_CURRENT_BINARY_DIR}/ogc-placement-alias.jsonl")
file(REMOVE "${alias_path}")
execute_process(
    COMMAND "${CLI}"
        --asset-source loose=/does/not/exist
        --private-manifest "${alias_path}"
        --private-reference-manifest "${alias_path}"
        --private-reference-placement-manifest "${alias_path}"
        missing-plugin.esp
    RESULT_VARIABLE alias_result)
if(alias_result EQUAL 0)
    message(FATAL_ERROR "three lexical private-output aliases were accepted")
endif()
if(EXISTS "${alias_path}")
    message(FATAL_ERROR "alias validation unexpectedly wrote an output")
endif()

set(missing_plugin_output
    "${CMAKE_CURRENT_BINARY_DIR}/ogc-placement-missing-plugin.jsonl")
file(REMOVE "${missing_plugin_output}")
execute_process(
    COMMAND "${CLI}"
        --asset-source loose=/does/not/exist
        --private-reference-placement-manifest "${missing_plugin_output}"
        missing-plugin.esp
    RESULT_VARIABLE missing_plugin_result)
if(missing_plugin_result EQUAL 0)
    message(FATAL_ERROR "missing plugin unexpectedly succeeded")
endif()
if(EXISTS "${missing_plugin_output}")
    message(FATAL_ERROR "missing plugin created a private output")
endif()
