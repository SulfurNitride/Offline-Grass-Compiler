if(NOT DEFINED COMPILER OR NOT DEFINED ROOT)
    message(FATAL_ERROR "COMPILER and ROOT are required")
endif()

file(REMOVE_RECURSE "${ROOT}")
file(MAKE_DIRECTORY "${ROOT}/Data")
set(CONFIG "${ROOT}/GrassControl.ini")
file(WRITE "${CONFIG}"
    "[RayCastConfig]\n"
    "Ray-cast-mode=0\n")

execute_process(
    COMMAND "${COMPILER}"
        --collision-scene-preflight
        --collision-ray-placement-preflight
        --grass-control-ini "${CONFIG}"
        --asset-source "loose=${ROOT}/Data"
        "missing-plugin.esm"
    OUTPUT_VARIABLE STDOUT_TEXT
    ERROR_VARIABLE STDERR_TEXT
    RESULT_VARIABLE RESULT
)

execute_process(
    COMMAND "${COMPILER}"
        --collision-scene-preflight
        --collision-ray-placement-preflight
        --grass-control-ini "${CONFIG}"
        --asset-source "loose=${ROOT}/Data"
        "missing-plugin.esm"
    OUTPUT_VARIABLE STDOUT_REPEAT
    ERROR_VARIABLE STDERR_REPEAT
    RESULT_VARIABLE RESULT_REPEAT
)

if(RESULT EQUAL 0)
    message(FATAL_ERROR "unsupported GrassControl config unexpectedly succeeded")
endif()
if(RESULT_REPEAT EQUAL 0)
    message(FATAL_ERROR "repeated unsupported GrassControl config unexpectedly succeeded")
endif()
if(NOT "${STDOUT_TEXT}" STREQUAL "${STDOUT_REPEAT}")
    message(FATAL_ERROR "repeated refusal stdout is not byte-identical")
endif()
if(NOT "${STDERR_TEXT}" STREQUAL "${STDERR_REPEAT}")
    message(FATAL_ERROR "repeated refusal stderr is not byte-identical")
endif()
if(NOT STDOUT_TEXT MATCHES "\\\"event\\\":\\\"collision-settings\\\"")
    message(FATAL_ERROR "collision-settings event is missing: ${STDOUT_TEXT}")
endif()
if(NOT STDOUT_TEXT MATCHES "\\\"declared_mode\\\":0")
    message(FATAL_ERROR "declared mode is missing: ${STDOUT_TEXT}")
endif()
if(NOT STDOUT_TEXT MATCHES "\\\"effective_mode\\\":1")
    message(FATAL_ERROR "effective mode is missing: ${STDOUT_TEXT}")
endif()
if(NOT STDOUT_TEXT MATCHES "pinned-ray-cast-mode-assignment-defect")
    message(FATAL_ERROR "mode defect blocker is missing: ${STDOUT_TEXT}")
endif()
if(STDOUT_TEXT MATCHES "\\\"event\\\":\\\"start\\\"")
    message(FATAL_ERROR "config refusal occurred after semantic execution began")
endif()
if(STDOUT_TEXT MATCHES "collision_cgid_assembly")
    message(FATAL_ERROR "config refusal emitted partial CGID assembly output")
endif()
if(STDERR_TEXT MATCHES "missing-plugin")
    message(FATAL_ERROR "plugin processing occurred before config refusal: ${STDERR_TEXT}")
endif()

file(GLOB ROOT_ENTRIES RELATIVE "${ROOT}" "${ROOT}/*")
list(SORT ROOT_ENTRIES)
if(NOT "${ROOT_ENTRIES}" STREQUAL "Data;GrassControl.ini")
    message(FATAL_ERROR "config refusal created an unexpected root artifact: ${ROOT_ENTRIES}")
endif()
file(GLOB DATA_ENTRIES RELATIVE "${ROOT}/Data" "${ROOT}/Data/*")
if(DATA_ENTRIES)
    message(FATAL_ERROR "config refusal created an unexpected Data artifact: ${DATA_ENTRIES}")
endif()
