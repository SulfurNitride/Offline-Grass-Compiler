if(NOT DEFINED WRITER OR NOT DEFINED COMPILER OR NOT DEFINED ROOT)
    message(FATAL_ERROR "collision preflight integration requires WRITER, COMPILER, ROOT")
endif()

# This CTest owns these exact build-test roots. Remove only them so repeated
# invocations cannot consume stale fixture output; no caller-supplied parent or
# wildcard is ever deleted.
file(REMOVE_RECURSE
    "${ROOT}" "${ROOT}-placement" "${ROOT}-failure"
    "${ROOT}-geometry-failure" "${ROOT}-blocked")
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

set(empty_assembly "${ROOT}/empty-assembly.ndjson")
execute_process(
    COMMAND "${COMPILER}" --collision-scene-preflight
        --collision-ray-placement-preflight
        --collision-cgid-assembly-preflight
        --collision-ray-depth 5
        --collision-ray-height 7.5
        --collision-layer-mask 1
        --asset-source "loose=${source}" "${plugin}"
    RESULT_VARIABLE empty_assembly_status
    OUTPUT_FILE "${empty_assembly}"
    ERROR_VARIABLE empty_assembly_stderr
)
if(NOT empty_assembly_status EQUAL 0)
    message(FATAL_ERROR "empty collision CGID assembly preflight failed (${empty_assembly_status}): ${empty_assembly_stderr}")
endif()
file(READ "${empty_assembly}" empty_assembly_text)
foreach(required_empty
    "\"collision_cgid_assembly_requested\":true"
    "\"assembly_status\":\"ready\""
    "\"assembly_types\":0"
    "\"assembly_instances\":0"
    "\"collision_cgid_assembly_encoded_bytes\":4"
    "\"collision_cgid_assembly_native_empty_policy_established\":false"
    "\"event\":\"collision-cgid-assembly-summary\""
    "\"empty_output_cells\":1"
    "\"native_empty_policy_established\":false")
    string(FIND "${empty_assembly_text}" "${required_empty}" empty_position)
    if(empty_position LESS 0)
        message(FATAL_ERROR "missing empty collision CGID assembly evidence ${required_empty}")
    endif()
endforeach()

set(placement_root "${ROOT}-placement")
file(MAKE_DIRECTORY "${placement_root}")
execute_process(
    COMMAND "${WRITER}" --write-cli-placement-fixture "${placement_root}"
    RESULT_VARIABLE placement_writer_status
    OUTPUT_VARIABLE placement_writer_stdout
    ERROR_VARIABLE placement_writer_stderr
)
if(NOT placement_writer_status EQUAL 0)
    message(FATAL_ERROR "placement fixture writer failed (${placement_writer_status}): ${placement_writer_stdout}${placement_writer_stderr}")
endif()
set(placement_plugin "${placement_root}/fixture.esm")
set(placement_source "${placement_root}/assets")
set(placement_one "${placement_root}/run-one.ndjson")
set(placement_two "${placement_root}/run-two.ndjson")
set(ray_args
    --collision-scene-preflight
    --collision-ray-placement-preflight
    --collision-ray-depth 5
    --collision-ray-height 7.5
    --collision-layer-mask 18446744073709551615
    --asset-source "loose=${placement_source}"
    "${placement_plugin}")
execute_process(
    COMMAND "${COMPILER}" ${ray_args}
    RESULT_VARIABLE placement_one_status
    OUTPUT_FILE "${placement_one}"
    ERROR_VARIABLE placement_one_stderr
)
if(NOT placement_one_status EQUAL 0)
    message(FATAL_ERROR "first collision ray placement preflight failed (${placement_one_status}): ${placement_one_stderr}")
endif()
execute_process(
    COMMAND "${COMPILER}" ${ray_args}
    RESULT_VARIABLE placement_two_status
    OUTPUT_FILE "${placement_two}"
    ERROR_VARIABLE placement_two_stderr
)
if(NOT placement_two_status EQUAL 0)
    message(FATAL_ERROR "second collision ray placement preflight failed (${placement_two_status}): ${placement_two_stderr}")
endif()
file(READ "${placement_one}" placement_first)
file(READ "${placement_two}" placement_second)
string(REGEX REPLACE "elapsed_seconds[^,}]*" "elapsed_seconds:0" placement_first_normalized "${placement_first}")
string(REGEX REPLACE "elapsed_seconds[^,}]*" "elapsed_seconds:0" placement_second_normalized "${placement_second}")
if(NOT placement_first_normalized STREQUAL placement_second_normalized)
    message(FATAL_ERROR "repeated collision ray placement output is not deterministic")
endif()
foreach(required_placement
    "\"event\":\"start\""
    "\"collision_ray_placement_enabled\":true"
    "\"collision_ray_depth\":5"
    "\"collision_ray_height\":7.5"
    "\"collision_layer_mask\":18446744073709551615"
    "\"collision_ray_placement_policy\":\"project-normalized-legacy-ray-placement\""
    "\"collision_ray_placement_status\":\"ready\""
    "\"collision_ray_placement_ran\":true"
    "\"collision_ray_scene_queries\":256"
    "\"collision_ray_accepted_unchanged\":125"
    "\"collision_ray_accepted_instances\":125"
    "\"collision_ray_rejected\":131"
    "\"collision_ray_baseline_accepted_instances\":256"
    "\"collision_ray_accepted_instance_delta\":-131"
    "\"ray_ready_cells\":1"
    "\"ray_blocked_cells\":0"
    "\"ray_failed_cells\":0"
    "\"ray_baseline_accepted_instances\":256"
    "\"ray_accepted_instance_delta\":-131"
    "\"outcome\":\"completed\""
    "\"native_scene_complete\":false"
)
    string(FIND "${placement_first}" "${required_placement}" placement_position)
    if(placement_position LESS 0)
        message(FATAL_ERROR "missing collision ray placement evidence ${required_placement}")
    endif()
endforeach()
set(assembly_one "${placement_root}/assembly-one.ndjson")
set(assembly_two "${placement_root}/assembly-two.ndjson")
set(assembly_args
    --collision-scene-preflight
    --collision-ray-placement-preflight
    --collision-cgid-assembly-preflight
    --collision-ray-depth 5
    --collision-ray-height 7.5
    --collision-layer-mask 18446744073709551615
    --asset-source "loose=${placement_source}"
    "${placement_plugin}")
execute_process(
    COMMAND "${COMPILER}" ${assembly_args}
    RESULT_VARIABLE assembly_one_status
    OUTPUT_FILE "${assembly_one}"
    ERROR_VARIABLE assembly_one_stderr
)
if(NOT assembly_one_status EQUAL 0)
    message(FATAL_ERROR "first collision CGID assembly preflight failed (${assembly_one_status}): ${assembly_one_stderr}")
endif()
execute_process(
    COMMAND "${COMPILER}" ${assembly_args}
    RESULT_VARIABLE assembly_two_status
    OUTPUT_FILE "${assembly_two}"
    ERROR_VARIABLE assembly_two_stderr
)
if(NOT assembly_two_status EQUAL 0)
    message(FATAL_ERROR "second collision CGID assembly preflight failed (${assembly_two_status}): ${assembly_two_stderr}")
endif()
file(READ "${assembly_one}" assembly_first)
file(READ "${assembly_two}" assembly_second)
string(REGEX REPLACE "elapsed_seconds[^,}]*" "elapsed_seconds:0" assembly_first_normalized "${assembly_first}")
string(REGEX REPLACE "elapsed_seconds[^,}]*" "elapsed_seconds:0" assembly_second_normalized "${assembly_second}")
if(NOT assembly_first_normalized STREQUAL assembly_second_normalized)
    message(FATAL_ERROR "repeated collision CGID assembly output is not deterministic")
endif()
foreach(required_assembly
    "\"collision_cgid_assembly_enabled\":true"
    "\"event\":\"grass-geometry\""
    "\"model_path\":\"meshes/grass.nif\""
    "\"collision_cgid_assembly_requested\":true"
    "\"collision_cgid_assembly_ran\":true"
    "\"collision_cgid_assembly_policy\":\"project-normalized-collision-logical-cgid\""
    "\"assembly_status\":\"ready\""
    "\"assembly_types\":1"
    "\"assembly_patches\":3"
    "\"assembly_instances\":125"
    "\"assembly_sha256\":\"8206ce76eab92c30fc6eb1e96fd537087b06e3323586f4c74bc309dcbacc4f0a\""
    "\"collision_cgid_assembly_measured_bytes\":4148"
    "\"collision_cgid_assembly_encoded_bytes\":4148"
    "\"collision_cgid_assembly_validation_status\":\"passed\""
    "\"collision_cgid_assembly_round_trip_status\":\"passed\""
    "\"collision_cgid_assembly_native_empty_policy_established\":false"
    "\"collision_cgid_assembly_publication_authorized\":false"
    "\"collision_cgid_assembly_output_written\":false"
    "\"event\":\"collision-cgid-assembly-summary\""
    "\"outcome\":\"completed\""
    "\"estimate_status\":\"collision-cgid-assembly-preflight-complete\""
    "\"ready_cells\":1"
    "\"blocked_cells\":0"
    "\"failed_cells\":0"
    "\"instances\":125"
    "\"encoded_bytes\":4148"
    "\"native_empty_policy_established\":false")
    string(FIND "${assembly_first}" "${required_assembly}" assembly_position)
    if(assembly_position LESS 0)
        message(FATAL_ERROR "missing collision CGID assembly evidence ${required_assembly}")
    endif()
endforeach()
string(FIND "${assembly_first}" "\"assembly_instances\":256" baseline_assembly_position)
if(NOT baseline_assembly_position LESS 0)
    message(FATAL_ERROR "collision CGID assembly incorrectly retained terrain-only instance count")
endif()
string(FIND "${assembly_first}" "\"event\":\"complete\"" assembly_complete_position)
if(assembly_complete_position LESS 0)
    message(FATAL_ERROR "successful collision CGID assembly omitted complete event")
endif()
file(GLOB_RECURSE assembly_cgid_files "${placement_root}/*.cgid")
if(assembly_cgid_files)
    message(FATAL_ERROR "collision CGID assembly created CGID output: ${assembly_cgid_files}")
endif()
file(GLOB_RECURSE assembly_private_files "${placement_root}/private/*")
if(assembly_private_files)
    message(FATAL_ERROR "collision CGID assembly created private output: ${assembly_private_files}")
endif()
if(EXISTS "${placement_root}/Grass" OR
   EXISTS "${placement_root}/staging" OR
   EXISTS "${placement_root}/temp")
    message(FATAL_ERROR "collision CGID assembly created forbidden output/staging")
endif()

set(geometry_failure_root "${ROOT}-geometry-failure")
file(MAKE_DIRECTORY "${geometry_failure_root}")
execute_process(
    COMMAND "${WRITER}" --write-cli-placement-fixture "${geometry_failure_root}"
    RESULT_VARIABLE geometry_writer_status
    OUTPUT_VARIABLE geometry_writer_stdout
    ERROR_VARIABLE geometry_writer_stderr
)
if(NOT geometry_writer_status EQUAL 0)
    message(FATAL_ERROR "geometry failure fixture writer failed (${geometry_writer_status}): ${geometry_writer_stdout}${geometry_writer_stderr}")
endif()
file(REMOVE "${geometry_failure_root}/assets/meshes/grass.nif")
set(geometry_assembly_args
    --collision-scene-preflight
    --collision-ray-placement-preflight
    --collision-cgid-assembly-preflight
    --collision-ray-depth 5
    --collision-ray-height 7.5
    --collision-layer-mask 18446744073709551615
    --asset-source "loose=${geometry_failure_root}/assets"
    "${geometry_failure_root}/fixture.esm")
execute_process(
    COMMAND "${COMPILER}" ${geometry_assembly_args}
    RESULT_VARIABLE geometry_failure_status
    OUTPUT_FILE "${geometry_failure_root}/run.ndjson"
    ERROR_VARIABLE geometry_failure_stderr
)
if(geometry_failure_status EQUAL 0)
    message(FATAL_ERROR "missing grass geometry unexpectedly succeeded")
endif()
file(READ "${geometry_failure_root}/run.ndjson" geometry_failure_text)
string(FIND "${geometry_failure_text}" "\"event\":\"complete\"" geometry_complete_position)
if(NOT geometry_complete_position LESS 0)
    message(FATAL_ERROR "missing grass geometry emitted complete event")
endif()
file(GLOB_RECURSE geometry_failure_cgid "${geometry_failure_root}/*.cgid")
if(geometry_failure_cgid)
    message(FATAL_ERROR "geometry failure created CGID output: ${geometry_failure_cgid}")
endif()
if(EXISTS "${geometry_failure_root}/Grass" OR
   EXISTS "${geometry_failure_root}/staging" OR
   EXISTS "${geometry_failure_root}/temp")
    message(FATAL_ERROR "geometry failure created forbidden output/staging")
endif()

set(blocked_root "${ROOT}-blocked")
file(MAKE_DIRECTORY "${blocked_root}")
execute_process(
    COMMAND "${WRITER}" --write-cli-placement-fixture "${blocked_root}"
    RESULT_VARIABLE blocked_writer_status
    OUTPUT_VARIABLE blocked_writer_stdout
    ERROR_VARIABLE blocked_writer_stderr
)
if(NOT blocked_writer_status EQUAL 0)
    message(FATAL_ERROR "blocked fixture writer failed (${blocked_writer_status}): ${blocked_writer_stdout}${blocked_writer_stderr}")
endif()
# Removing both the collision source and grass source makes the cell
# semantically blocked before assembly. The assembly mode must not resolve the
# missing grass source for this not-run cell.
file(REMOVE
    "${blocked_root}/assets/meshes/ready.nif"
    "${blocked_root}/assets/meshes/grass.nif")
set(blocked_output "${blocked_root}/run.ndjson")
set(blocked_assembly_args
    --collision-scene-preflight
    --collision-ray-placement-preflight
    --collision-cgid-assembly-preflight
    --collision-ray-depth 5
    --collision-ray-height 7.5
    --collision-layer-mask 18446744073709551615
    --asset-source "loose=${blocked_root}/assets"
    "${blocked_root}/fixture.esm")
execute_process(
    COMMAND "${COMPILER}" ${blocked_assembly_args}
    RESULT_VARIABLE blocked_status
    OUTPUT_FILE "${blocked_output}"
    ERROR_VARIABLE blocked_stderr
)
if(NOT blocked_status EQUAL 0)
    message(FATAL_ERROR "semantic blocked collision assembly unexpectedly failed (${blocked_status}): ${blocked_stderr}")
endif()
file(READ "${blocked_output}" blocked_text)
foreach(required_blocked
    "\"collision_ray_placement_status\":\"blocked\""
    "\"collision_cgid_assembly_requested\":true"
    "\"collision_cgid_assembly_ran\":false"
    "\"assembly_status\":\"blocked\""
    "\"event\":\"collision-cgid-assembly-summary\""
    "\"outcome\":\"completed\""
    "\"blocked_cells\":1"
    "\"failed_cells\":0")
    string(FIND "${blocked_text}" "${required_blocked}" blocked_position)
    if(blocked_position LESS 0)
        message(FATAL_ERROR "missing semantic blocked collision assembly evidence ${required_blocked}")
    endif()
endforeach()
string(FIND "${blocked_text}" "\"event\":\"grass-geometry\"" blocked_geometry_position)
if(NOT blocked_geometry_position LESS 0)
    message(FATAL_ERROR "blocked collision assembly resolved grass geometry")
endif()
string(FIND "${blocked_text}" "\"event\":\"complete\"" blocked_complete_position)
if(blocked_complete_position LESS 0)
    message(FATAL_ERROR "semantic blocked collision assembly omitted complete event")
endif()
file(GLOB_RECURSE blocked_cgid_files "${blocked_root}/*.cgid")
if(blocked_cgid_files)
    message(FATAL_ERROR "blocked collision assembly created CGID output: ${blocked_cgid_files}")
endif()
if(EXISTS "${blocked_root}/Grass" OR
   EXISTS "${blocked_root}/staging" OR
   EXISTS "${blocked_root}/temp")
    message(FATAL_ERROR "blocked collision assembly created forbidden output/staging")
endif()

file(GLOB_RECURSE placement_cgid_files "${placement_root}/*.cgid")
if(placement_cgid_files)
    message(FATAL_ERROR "collision ray placement created CGID output: ${placement_cgid_files}")
endif()
file(GLOB_RECURSE placement_private_files "${placement_root}/private/*")
if(placement_private_files)
    message(FATAL_ERROR "collision ray placement created private output: ${placement_private_files}")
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
        --collision-ray-placement-preflight
        --collision-cgid-assembly-preflight
        --collision-ray-depth 5
        --collision-ray-height 7.5
        --collision-layer-mask 18446744073709551615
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
    "\"collision_ray_placement_status\":\"failed\""
    "\"collision_ray_placement_ran\":false"
    "\"ray_failed_cells\":1"
    "\"collision_cgid_assembly_enabled\":true"
    "\"event\":\"collision-cgid-assembly-summary\""
    "\"failed_cells\":1"
)
    string(FIND "${failure_text}" "${required_failure}" failure_position)
    if(failure_position LESS 0)
        message(FATAL_ERROR "missing operational failure field ${required_failure}")
    endif()
endforeach()
string(FIND "${failure_text}" "\"event\":\"collision-scene-preflight-outcome\"" failure_scene_outcome_position)
string(FIND "${failure_text}" "\"event\":\"collision-cgid-assembly-summary\"" failure_assembly_summary_position)
if(failure_scene_outcome_position LESS 0 OR failure_assembly_summary_position LESS 0 OR
   NOT failure_scene_outcome_position LESS failure_assembly_summary_position)
    message(FATAL_ERROR "operational assembly summary was not emitted after the scene outcome")
endif()
string(FIND "${failure_text}" "\"event\":\"complete\"" complete_position)
if(NOT complete_position LESS 0)
    message(FATAL_ERROR "operational collision preflight emitted a complete event")
endif()
