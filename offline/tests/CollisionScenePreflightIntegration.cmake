if(NOT DEFINED WRITER OR NOT DEFINED COMPILER OR NOT DEFINED ROOT)
    message(FATAL_ERROR "collision preflight integration requires WRITER, COMPILER, ROOT")
endif()

# This CTest owns these exact build-test roots. Remove only them so repeated
# invocations cannot consume stale fixture output; no caller-supplied parent or
# wildcard is ever deleted.
file(REMOVE_RECURSE "${ROOT}" "${ROOT}-failure")
file(MAKE_DIRECTORY "${ROOT}")
execute_process(
    COMMAND "${WRITER}" --write-cli-fixture "${ROOT}"
    RESULT_VARIABLE writer_status
    OUTPUT_VARIABLE writer_stdout
    ERROR_VARIABLE writer_stderr
)
if(NOT writer_status EQUAL 0)
    message(FATAL_ERROR "fixture writer failed (${writer_status}): ${writer_stdout}${writer_stderr}")
endif()

set(plugin "${ROOT}/fixture.esm")
set(source "${ROOT}/assets")
set(run_one "${ROOT}/run-one.ndjson")
set(run_two "${ROOT}/run-two.ndjson")
execute_process(
    COMMAND "${COMPILER}" --collision-scene-preflight
        --asset-source "loose=${source}" "${plugin}"
    RESULT_VARIABLE first_status
    OUTPUT_FILE "${run_one}"
    ERROR_VARIABLE first_stderr
)
if(NOT first_status EQUAL 0)
    message(FATAL_ERROR "first compile-plan preflight failed (${first_status}): ${first_stderr}")
endif()
execute_process(
    COMMAND "${COMPILER}" --collision-scene-preflight
        --asset-source "loose=${source}" "${plugin}"
    RESULT_VARIABLE second_status
    OUTPUT_FILE "${run_two}"
    ERROR_VARIABLE second_stderr
)
if(NOT second_status EQUAL 0)
    message(FATAL_ERROR "second compile-plan preflight failed (${second_status}): ${second_stderr}")
endif()

file(READ "${run_one}" first)
file(READ "${run_two}" second)
string(REGEX REPLACE "elapsed_seconds[^,}]*" "elapsed_seconds:0" first_normalized "${first}")
string(REGEX REPLACE "elapsed_seconds[^,}]*" "elapsed_seconds:0" second_normalized "${second}")
if(NOT first_normalized STREQUAL second_normalized)
    message(FATAL_ERROR "repeated collision preflight output is not deterministic")
endif()

foreach(required
    "\"event\":\"asset-source\""
    "\"event\":\"start\""
    "\"event\":\"collision-scene-preflight-prerequisites\""
    "\"event\":\"cell\""
    "\"collision_scene_result\":\"project-normalized-direct-slice-provider\""
    "\"collision_scene_provider_result\":\"project-normalized-direct-slice-provider\""
    "\"collision_scene_native_complete\":false"
    "\"collision_scene_provider_ready\":true"
    "\"collision_scene_provider_scene_count\":1"
    "\"collision_scene_provider_query_workspace\":4096"
    "\"event\":\"collision-scene-preflight-summary\""
    "\"provider_ready_cells\":1"
    "\"provider_scenes\":1"
    "\"provider_query_workspace\":4096"
    "\"outcome\":\"completed\""
    "\"event\":\"collision-scene-preflight-outcome\""
    "\"status\":\"diagnostic-complete\""
)
    string(FIND "${first}" "${required}" required_position)
    if(required_position LESS 0)
        message(FATAL_ERROR "missing required event field ${required}")
    endif()
endforeach()

string(FIND "${first}" "\"event\":\"start\"" start_position)
string(FIND "${first}" "\"event\":\"asset-source\"" source_position)
string(FIND "${first}" "\"event\":\"collision-scene-preflight-prerequisites\"" prerequisite_position)
string(FIND "${first}" "\"event\":\"cell\"" cell_position)
string(FIND "${first}" "\"event\":\"collision-scene-preflight-summary\"" summary_position)
if(NOT start_position LESS source_position OR
   NOT source_position LESS prerequisite_position OR
   NOT prerequisite_position LESS cell_position OR
   NOT cell_position LESS summary_position)
    message(FATAL_ERROR "collision preflight events are not ordered deterministically")
endif()

file(GLOB_RECURSE cgid_files "${ROOT}/*.cgid")
if(cgid_files)
    message(FATAL_ERROR "collision preflight created CGID output: ${cgid_files}")
endif()
file(GLOB_RECURSE private_files "${ROOT}/private/*")
if(private_files)
    message(FATAL_ERROR "collision preflight created private output: ${private_files}")
endif()

set(failure_root "${ROOT}-failure")
set(failure_plugin "${failure_root}/fixture.esm")
set(failure_source "${failure_root}/assets")
set(failure_output "${failure_root}/run.ndjson")
file(MAKE_DIRECTORY "${failure_root}")
execute_process(
    COMMAND "${WRITER}" --write-cli-failure-fixture "${failure_root}"
    RESULT_VARIABLE failure_writer_status
    OUTPUT_VARIABLE failure_writer_stdout
    ERROR_VARIABLE failure_writer_stderr
)
if(NOT failure_writer_status EQUAL 0)
    message(FATAL_ERROR "failure fixture writer failed (${failure_writer_status}): ${failure_writer_stdout}${failure_writer_stderr}")
endif()
execute_process(
    COMMAND "${COMPILER}" --collision-scene-preflight
        --asset-source "loose=${failure_source}" "${failure_plugin}"
    RESULT_VARIABLE failure_status
    OUTPUT_FILE "${failure_output}"
    ERROR_VARIABLE failure_stderr
)
if(failure_status EQUAL 0)
    message(FATAL_ERROR "resource-limit collision preflight unexpectedly succeeded")
endif()
file(READ "${failure_output}" failure_text)
foreach(required_failure
    "\"event\":\"collision-scene-preflight-summary\""
    "\"outcome\":\"failed\""
    "\"operational_failure\":true"
    "\"event\":\"collision-scene-preflight-outcome\""
    "\"status\":\"operational-failure\""
)
    string(FIND "${failure_text}" "${required_failure}" failure_position)
    if(failure_position LESS 0)
        message(FATAL_ERROR "missing operational failure field ${required_failure}")
    endif()
endforeach()
string(FIND "${failure_text}" "\"event\":\"complete\"" complete_position)
if(NOT complete_position LESS 0)
    message(FATAL_ERROR "operational collision preflight emitted a complete event")
endif()
