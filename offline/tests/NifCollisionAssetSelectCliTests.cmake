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
