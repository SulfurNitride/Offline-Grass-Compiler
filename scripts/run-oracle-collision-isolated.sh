#!/usr/bin/env bash
set -euo pipefail

if [[ "$#" -lt 2 || "$#" -gt 8 ]]; then
    echo "usage: run-oracle-collision-isolated.sh RELATIVE-MESH-PATH CAPTURE-DIRECTORY [--capture-loaded-window|--capture-motion-set-rotation-window|--capture-motion-set-rotation-experiment|--capture-owner-rotation-trace|--capture-owner-rotation-m00|--capture-owner-rotation-branch-triad --schema25-branch m00|m11|m22|control|--diagnose-process-ownership|--prelaunch-setup-only|--prelaunch-staging-only [--stage-controlled-owner-model]]" >&2
    exit 2
fi

capture_loaded_window=0
diagnose_process_ownership=0
capture_motion_window=0
capture_motion_experiment=0
capture_owner_rotation_trace=0
capture_owner_rotation_m00=0
capture_owner_rotation_branch_triad=0
schema25_branch=""
schema25_role=""
prelaunch_setup_only=0
prelaunch_staging_only=0
stage_controlled_owner_model=0
loaded_window_target_rva="0x0B21760"
loaded_window_leaf="loaded-window-00B21760.bin"
if [[ "$#" -gt 2 ]]; then
    optional_args=("${@:3}")
    for ((optional_index = 0; optional_index < ${#optional_args[@]}; optional_index++)); do
        optional_mode="${optional_args[optional_index]}"
        case "${optional_mode}" in
            --capture-loaded-window)
                [[ "${capture_loaded_window}" == 0 ]] || { echo "Refusing to run: duplicate optional mode." >&2; exit 2; }
                capture_loaded_window=1
                ;;
            --capture-motion-set-rotation-window)
                [[ "${capture_motion_window}" == 0 ]] || { echo "Refusing to run: duplicate optional mode." >&2; exit 2; }
                capture_motion_window=1
                ;;
            --capture-motion-set-rotation-experiment)
                [[ "${capture_motion_experiment}" == 0 ]] || { echo "Refusing to run: duplicate optional mode." >&2; exit 2; }
                capture_motion_experiment=1
                ;;
            --capture-owner-rotation-trace)
                [[ "${capture_owner_rotation_trace}" == 0 ]] || { echo "Refusing to run: duplicate optional mode." >&2; exit 2; }
                capture_owner_rotation_trace=1
                ;;
            --capture-owner-rotation-m00)
                [[ "${capture_owner_rotation_m00}" == 0 ]] || { echo "Refusing to run: duplicate optional mode." >&2; exit 2; }
                capture_owner_rotation_m00=1
                ;;
            --capture-owner-rotation-branch-triad|--capture-owner-rotation-branch-triad-m00|--capture-owner-rotation-branch-triad-m11|--capture-owner-rotation-branch-triad-m22|--capture-owner-rotation-branch-triad-control)
                [[ "${capture_owner_rotation_branch_triad}" == 0 ]] || { echo "Refusing to run: duplicate optional mode." >&2; exit 2; }
                capture_owner_rotation_branch_triad=1
                if [[ "${optional_mode}" != "--capture-owner-rotation-branch-triad" ]]; then
                    schema25_branch="${optional_mode##*-}"
                fi
                ;;
            --capture-owner-rotation-branch)
                [[ "${capture_owner_rotation_branch_triad}" == 0 ]] || { echo "Refusing to run: duplicate optional mode." >&2; exit 2; }
                ((optional_index++ < ${#optional_args[@]})) || { echo "Refusing to run: schema25 branch value is missing." >&2; exit 2; }
                capture_owner_rotation_branch_triad=1
                schema25_branch="${optional_args[optional_index]}"
                ;;
            --schema25-branch|--branch)
                ((optional_index++ < ${#optional_args[@]})) || { echo "Refusing to run: schema25 branch value is missing." >&2; exit 2; }
                [[ -z "${schema25_branch}" ]] || { echo "Refusing to run: duplicate schema25 branch." >&2; exit 2; }
                schema25_branch="${optional_args[optional_index]}"
                ;;
            --schema25-branch=*|--branch=*)
                [[ -z "${schema25_branch}" ]] || { echo "Refusing to run: duplicate schema25 branch." >&2; exit 2; }
                schema25_branch="${optional_mode#*=}"
                ;;
            --schema25-role=*)
                [[ -z "${schema25_role}" ]] || { echo "Refusing to run: duplicate schema25 role." >&2; exit 2; }
                schema25_role="${optional_mode#*=}"
                ;;
            --schema25-role|--role)
                ((optional_index++ < ${#optional_args[@]})) || { echo "Refusing to run: schema25 role value is missing." >&2; exit 2; }
                [[ -z "${schema25_role}" ]] || { echo "Refusing to run: duplicate schema25 role." >&2; exit 2; }
                schema25_role="${optional_args[optional_index]}"
                ;;
            --capture-motion-set-rotation-abi-observer)
                echo "Refusing to run: --capture-motion-set-rotation-abi-observer is unavailable (unwind_metadata_unproven); use --capture-motion-set-rotation-experiment for static SetRotation evidence." >&2
                exit 2
                ;;
            --diagnose-process-ownership)
                [[ "${diagnose_process_ownership}" == 0 ]] || { echo "Refusing to run: duplicate optional mode." >&2; exit 2; }
                diagnose_process_ownership=1
                ;;
            --prelaunch-setup-only)
                [[ "${prelaunch_setup_only}" == 0 ]] || { echo "Refusing to run: duplicate optional mode." >&2; exit 2; }
                prelaunch_setup_only=1
                ;;
            --prelaunch-staging-only)
                [[ "${prelaunch_staging_only}" == 0 ]] || { echo "Refusing to run: duplicate optional mode." >&2; exit 2; }
                prelaunch_staging_only=1
                ;;
            --stage-controlled-owner-model)
                [[ "${stage_controlled_owner_model}" == 0 ]] || { echo "Refusing to run: duplicate optional mode." >&2; exit 2; }
                stage_controlled_owner_model=1
                ;;
            *)
                echo "Refusing to run: unknown optional capture mode." >&2
                exit 2
                ;;
        esac
    done
fi
if [[ "${capture_loaded_window}" == 1 &&
    "${diagnose_process_ownership}" == 1 ]]; then
    echo "usage: loaded-window and process-ownership diagnostics are mutually exclusive" >&2
    exit 2
fi
if [[ "${capture_owner_rotation_trace}" == 1 &&
    ( "${capture_motion_experiment}" == 1 ||
      "${capture_motion_window}" == 1 ||
      "${capture_loaded_window}" == 1 ||
      "${diagnose_process_ownership}" == 1 ||
      "${capture_owner_rotation_m00}" == 1 ||
      "${capture_owner_rotation_branch_triad}" == 1 ) ]]; then
    echo "Refusing to run: controlled owner-rotation trace cannot be combined with another mode." >&2
    exit 2
fi
if [[ "${capture_owner_rotation_m00}" == 1 &&
    ( "${capture_motion_experiment}" == 1 ||
      "${capture_motion_window}" == 1 ||
      "${capture_loaded_window}" == 1 ||
      "${diagnose_process_ownership}" == 1 ||
      "${capture_owner_rotation_trace}" == 1 ||
      "${capture_owner_rotation_branch_triad}" == 1 ) ]]; then
    echo "Refusing to run: controlled m00 owner-rotation capture cannot be combined with another mode." >&2
    exit 2
fi
if [[ "${prelaunch_setup_only}" == 1 &&
    ( "${capture_loaded_window}" == 1 ||
      "${capture_motion_window}" == 1 ||
      "${capture_motion_experiment}" == 1 ||
      "${capture_owner_rotation_trace}" == 1 ||
      "${capture_owner_rotation_m00}" == 1 ||
      "${capture_owner_rotation_branch_triad}" == 1 ||
      "${diagnose_process_ownership}" == 1 ||
      "${prelaunch_staging_only}" == 1 ) ]]; then
    echo "Refusing to run: prelaunch setup-only cannot be combined with capture or diagnostic modes." >&2
    exit 2
fi
if [[ "${prelaunch_staging_only}" == 1 &&
    ( "${capture_loaded_window}" == 1 ||
      "${capture_motion_window}" == 1 ||
      "${capture_motion_experiment}" == 1 ||
      "${capture_owner_rotation_trace}" == 1 ||
      "${diagnose_process_ownership}" == 1 ||
      "${capture_owner_rotation_branch_triad}" == 1 ||
      "${prelaunch_setup_only}" == 1 ) ]]; then
    echo "Refusing to run: prelaunch staging-only cannot be combined with capture, diagnostic, or setup-only modes." >&2
    exit 2
fi
if [[ "${prelaunch_staging_only}" == 1 &&
    "${capture_owner_rotation_m00}" == 1 &&
    "${stage_controlled_owner_model}" == 1 ]]; then
    echo "Refusing to run: m00 staging selects its controlled model without a duplicate staging option." >&2
    exit 2
fi
if [[ "${stage_controlled_owner_model}" == 1 &&
    "${prelaunch_staging_only}" != 1 ]]; then
    echo "Refusing to run: --stage-controlled-owner-model requires --prelaunch-staging-only." >&2
    exit 2
fi
if [[ "${capture_owner_rotation_branch_triad}" == 1 &&
    "${schema25_branch}" != "m00" &&
    "${schema25_branch}" != "m11" &&
    "${schema25_branch}" != "m22" &&
    "${schema25_branch}" != "control" ]]; then
    echo "Refusing to run: schema25 branch selection must be exactly m00, m11, m22, or control." >&2
    exit 2
fi
if [[ "${capture_owner_rotation_branch_triad}" == 1 ]]; then
    case "${schema25_branch}:${schema25_role}" in
        m00:20260826-schema25-m00-run-01|m00:20260826-schema25-m00-run-02|m00:20260826-schema25-m00-run-03)
            ;;
        m11:20260826-schema25-m11-run-01|m11:20260826-schema25-m11-run-02|m11:20260826-schema25-m11-run-03)
            ;;
        m22:20260826-schema25-m22-run-01|m22:20260826-schema25-m22-run-02|m22:20260826-schema25-m22-run-03)
            ;;
        control:20260826-schema25-pine05-control-01) ;;
        *) echo "Refusing to run: schema25 role does not match the closed branch/order contract." >&2; exit 2 ;;
    esac
fi
if [[ "${capture_owner_rotation_branch_triad}" != 1 &&
    -n "${schema25_branch}" ]]; then
    echo "Refusing to run: --schema25-branch requires --capture-owner-rotation-branch-triad." >&2
    exit 2
fi

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
script_path="$(realpath -e -- "${BASH_SOURCE[0]}" 2>/dev/null || true)"
profile_attestor="${project_root}/tools/attest_selected_proton_profile.py"
expected_profile_attestor_sha256="d165c78f805617fdac3d7843522917c918112415fde8bfeefbf59a6a5f1f0dcd"
source "${project_root}/scripts/observer-cgroup-scope.sh"
if [[ -z "${script_path}" || ! -f "${script_path}" || -L "${script_path}" ]]; then
    echo "Refusing to run: runner script identity could not be held." >&2
    exit 1
fi
observer_scope_bootstrap "${script_path}" "$@"
observer_scope_validate_and_hold || exit 1
source "${project_root}/scripts/observer-process-lifecycle.sh"
observer_enable_cgroup_scope || {
    echo "Refusing to run: authenticated scoped cleanup boundary could not be enabled." >&2
    exit 1
}
observer_register_sensitive_fd "${OBSERVER_CGROUP_DIR_FD}" || {
    echo "Refusing to run: held cgroup FD could not be registered." >&2
    exit 1
}
source_game="${project_root}/Skyrim Special Edition"
model_path="$1"
capture_directory_input="$2"

if [[ -z "${model_path}" || "${#model_path}" -gt 512 ||
    "${model_path}" != meshes/*.nif || "${model_path}" != "${model_path,,}" ||
    "${model_path}" == /* || "${model_path}" == *'\\'* ||
    "${model_path}" == *'..'* || "${model_path}" == *'//'* ||
    "${model_path}" == *$'\n'* || "${model_path}" == *$'\r'* ||
    "${model_path}" == *$'\t'* ]]; then
    echo "Refusing to run: model input is not one canonical relative meshes/*.nif path." >&2
    exit 1
fi
if [[ "${capture_motion_experiment}" == 1 &&
      "${model_path}" != "meshes/landscape/trees/treepineforest04.nif" ]]; then
    echo "Refusing to run: SetRotation experiment is pinned to pine04." >&2
    exit 1
fi
if [[ "${capture_owner_rotation_trace}" == 1 &&
      "${model_path}" != "meshes/landscape/trees/treepineforest05.nif" ]]; then
    echo "Refusing to run: controlled owner-rotation trace is pinned to pine05." >&2
    exit 1
fi
if [[ "${capture_owner_rotation_m00}" == 1 &&
      "${model_path}" != "meshes/landscape/trees/treepineforest05.nif" ]]; then
    echo "Refusing to run: controlled m00 owner-rotation capture is pinned to pine05." >&2
    exit 1
fi
if [[ "${stage_controlled_owner_model}" == 1 &&
      "${model_path}" != "meshes/landscape/trees/treepineforest05.nif" ]]; then
    echo "Refusing to run: controlled owner model staging is pinned to pine05." >&2
    exit 1
fi

captures_private_root="${project_root}/captures/private"
if [[ ! -d "${captures_private_root}" || -L "${captures_private_root}" ]]; then
    echo "Refusing to run: captures/private must be a real directory." >&2
    exit 1
fi
captures_private_root="$(realpath -e -- "${captures_private_root}")"
case "${capture_directory_input}" in
    /*) capture_directory_candidate="${capture_directory_input}" ;;
    *) capture_directory_candidate="${PWD}/${capture_directory_input}" ;;
esac
capture_leaf="$(basename -- "${capture_directory_candidate}")"
capture_parent_input="$(dirname -- "${capture_directory_candidate}")"
capture_parent="$(realpath -e -- "${capture_parent_input}" 2>/dev/null || true)"
if [[ -z "${capture_parent}" || "${capture_parent}" != "${captures_private_root}" ||
    -z "${capture_leaf}" || "${capture_leaf}" == "." ||
    "${capture_leaf}" == ".." ||
    -e "${capture_directory_candidate}" ||
    -L "${capture_directory_candidate}" ]]; then
    echo "Refusing to run: capture directory must be a new exact child of captures/private." >&2
    exit 1
fi
mkdir -m 700 -- "${capture_directory_candidate}"
if [[ -L "${capture_directory_candidate}" ]]; then
    echo "Refusing to run: capture directory became a symlink." >&2
    exit 1
fi
capture_directory="$(realpath -e -- "${capture_directory_candidate}")"
if [[ "${capture_directory}" != "${captures_private_root}/"* ||
    "${capture_directory}" == "${captures_private_root}" ||
    "$(dirname -- "${capture_directory}")" != "${captures_private_root}" ]]; then
    echo "Refusing to run: capture directory escaped captures/private." >&2
    exit 1
fi
exec {capture_directory_fd}<"${capture_directory}"
observer_register_sensitive_fd "${capture_directory_fd}" || {
    echo "Refusing to run: capture directory FD could not be registered." >&2
    exit 1
}
capture_directory_device="$(stat -Lc '%d' "/proc/self/fd/${capture_directory_fd}")"
capture_directory_inode="$(stat -Lc '%i' "/proc/self/fd/${capture_directory_fd}")"
if [[ ! "${capture_directory_device}" =~ ^[0-9]+$ ||
    ! "${capture_directory_inode}" =~ ^[0-9]+$ ]]; then
    echo "Refusing to run: capture directory identity could not be held." >&2
    exit 1
fi

runtime_private_root="${project_root}/runtime/private"
if [[ ! -d "${runtime_private_root}" || -L "${runtime_private_root}" ]]; then
    echo "Refusing to run: runtime/private must be a real directory." >&2
    exit 1
fi
runtime_private_root="$(realpath -e -- "${runtime_private_root}")"
runtime_root="${runtime_private_root}/collision-loader-$(date -u +%Y%m%dT%H%M%SZ)-$$"
if [[ -e "${runtime_root}" || -L "${runtime_root}" ]]; then
    echo "Refusing to run: fresh runtime directory already exists." >&2
    exit 1
fi
mkdir -m 700 -- "${runtime_root}"
runtime_root="$(realpath -e -- "${runtime_root}")"
if [[ "${runtime_root}" != "${runtime_private_root}/"* ]]; then
    echo "Refusing to run: runtime directory escaped runtime/private." >&2
    exit 1
fi
exec {runtime_directory_fd}<"${runtime_root}"
observer_register_sensitive_fd "${runtime_directory_fd}" || {
    echo "Refusing to run: runtime directory FD could not be registered." >&2
    exit 1
}
runtime_directory_device="$(stat -Lc '%d' "/proc/self/fd/${runtime_directory_fd}")"
runtime_directory_inode="$(stat -Lc '%i' "/proc/self/fd/${runtime_directory_fd}")"
if [[ ! "${runtime_directory_device}" =~ ^[0-9]+$ ||
    ! "${runtime_directory_inode}" =~ ^[0-9]+$ ]]; then
    echo "Refusing to run: runtime directory identity could not be held." >&2
    exit 1
fi
OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD="${runtime_directory_fd}"
OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE="${runtime_directory_device}"
OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE="${runtime_directory_inode}"
export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD
export OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE
export OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE
prefix_root="${runtime_root}/compatdata"
prefix_pfx="${prefix_root}/pfx"
overlay_game="${runtime_root}/game-overlay"
proton_root="/var/home/luke/.local/share/Steam/steamapps/common/Proton 10.0"
proton_bin="${proton_root}/proton"
wineserver_bin="${proton_root}/files/bin/wineserver"
wine64_bin="${proton_root}/files/bin/wine64"
ntdll_unix_bin="${proton_root}/files/lib/wine/x86_64-unix/ntdll.so"
ntdll_windows_bin="${proton_root}/files/lib/wine/x86_64-windows/ntdll.dll"
profile_attestor="${project_root}/tools/attest_selected_proton_profile.py"
selected_proton_profile_id="ogc.selected-proton-10.0-5-input-v1"
selected_proton_profile_sha256="e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7"
expected_proton_script_sha256="f07e19d289a4c7a1a9047bb123a2f630b54ceef1ee2ba0d96d1990a68055635e"
expected_wineserver_sha256="e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149"
expected_wine64_sha256="0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35"
expected_ntdll_unix_sha256="fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3"
expected_ntdll_windows_sha256="99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f"
expected_profile_attestor_sha256="d165c78f805617fdac3d7843522917c918112415fde8bfeefbf59a6a5f1f0dcd"
steam_client="/var/home/luke/.local/share/Steam"
plugin_source="${project_root}/build/validation-win-release/GrassOracle.dll"
address_library_source="/var/home/luke/Games/Skyrim Modded/mods/Address Library for SKSE Plugins/SKSE/Plugins/versionlib-1-6-1170-0.bin"
controlled_trace_source="${captures_private_root}/20260823-controlled-rigid-rotation/treepineforest05-trace-positive.nif"
controlled_trace_hash="2ca6649a02b1e3edb4a8075c449a176ae08d983f482199e106741b32d4df40b1"
branch_patcher="${project_root}/tools/patch_controlled_branch_triad_rotation.py"
branch_patcher_sha256="5aa2d135e3ccd4fa2c02a304ebb846fb993a88e119c7d7f6c927d49e402f0442"
branch_base_source="${captures_private_root}/20260823-controlled-rigid-rotation/treepineforest05-original.nif"
branch_base_hash="971d90c50208ebc4cb32d4f2ff7665e30bdaeda3163ecd25066dd33677114bd3"
controlled_m00_source="${captures_private_root}/20260823-controlled-rigid-rotation/treepineforest05-largest-m00-v2.nif"
controlled_m00_hash="1150c44b8923c4eb68587de3d0429b4c9ef83b497431137a3c4bee3122ffb79f"
documents="${prefix_pfx}/drive_c/users/steamuser/Documents"
ini_directory="${documents}/My Games/Skyrim Special Edition"
oracle_log_directory="${documents}/My Games/Skyrim.INI/SKSE"
log_file="${oracle_log_directory}/GrassOracle.log"
proton_log_directory="${capture_directory}/proton-logs"
gamescope_bin="$(command -v gamescope || true)"
headless_fixture_launcher="${project_root}/scripts/launch-headless-fixture.sh"
capture_window_tool="${project_root}/tools/capture_process_window.py"
ownership_diagnostic_tool="${project_root}/tools/diagnose_process_ownership.py"
observer_prefix_scan_tool="${project_root}/scripts/observer-prefix-process-scan.py"
cleanup_evidence_writer="${project_root}/tools/write_observer_cleanup_failure.py"
native_outcome_writer="${project_root}/tools/write_collision_native_outcome.py"
prelaunch_setup_writer="${project_root}/tools/write_collision_prelaunch_setup.py"
native_outcome_writer_sha256="4e1387232a88acfb936f16f40962021dc7533a6ea6669d45bee5952d572f8d0b"
prelaunch_setup_writer_sha256="86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39"
registry_query_validator="${project_root}/tools/validate_collision_registry_query.py"
registry_transport_tool="${project_root}/tools/run_collision_registry_transport.py"
capture_manifest_tool="${project_root}/tools/write_collision_capture_manifest.py"
capture_validation_tool="${project_root}/tools/validate_collision_capture.py"
schema25_summarizer_tool="${project_root}/tools/summarize_collision_capture_schema25.py"
collision_lifecycle="${project_root}/scripts/observer-collision-runner-lifecycle.sh"
prelaunch_setup_helper="${project_root}/scripts/observer-collision-prelaunch-setup.sh"
expected_registry_transport_sha256="5e304114bd1b466b70e2696846cb0d5875efd82736d7a62ce5f36ccc8ebfddd0"
expected_registry_validator_sha256="3967bc3af8685e90fbe12f9cd2a9572324ce24d532f46aa9a10bc6f844c0fca1"
expected_capture_manifest_sha256="9e8c87f0c0d6371044a2cf1fc437ba30407180f5132305ea813a965423c1bad5"
expected_capture_validation_sha256="3552b32e17a3bda40e9a5460c7c96d09d5ab49d0638e1ef088f41b178319a28d"
expected_schema25_summarizer_sha256="6f9bcf573187b8a4307be296bf9e652f96c0b5472741fd2a43df5a62c7c9d9ff"
expected_summarizer_sha256="da54de106b29845408f08d998b71d18cb3d1d1bdeef92f80a5283e7fe7113bff"
OBSERVER_PREFIX_INITIALIZED=0
controlled_trace_mode="${capture_owner_rotation_trace}"
controlled_m00_mode="${capture_owner_rotation_m00}"
controlled_branch_triad_mode="${capture_owner_rotation_branch_triad}"
controlled_model_stage_mode="${stage_controlled_owner_model}"
if [[ "${capture_owner_rotation_m00}" == 1 ]]; then
    controlled_model_stage_mode=1
    controlled_trace_source="${controlled_m00_source}"
    controlled_trace_hash="${controlled_m00_hash}"
fi
if [[ "${capture_owner_rotation_branch_triad}" == 1 ]]; then
    controlled_model_stage_mode=1
    controlled_trace_source="${captures_private_root}/20260823-controlled-rigid-rotation/treepineforest05-schema25-${schema25_branch}.nif"
    case "${schema25_branch}" in
        m00) controlled_trace_hash="8e90fbc8f14d15053844484d1280ce0d8f9e2e1065f974dfebeb51e4620a2093" ;;
        m11) controlled_trace_hash="a1182423fca79ee35b4884b4c1bab35ae913926c82bbeb04dddcc1f39d4fa5c0" ;;
        m22) controlled_trace_hash="773dc4e836129146b5b03d4d2cdf73ad695c8397c437731396710173baec6b4a" ;;
        control) controlled_trace_source=""; controlled_trace_hash=""; controlled_model_stage_mode=0 ;;
    esac
fi
capture_set_rotation_experiment="${capture_motion_experiment}"
if [[ "${capture_owner_rotation_trace}" == 1 ||
      "${capture_owner_rotation_m00}" == 1 ||
      ( "${capture_owner_rotation_branch_triad}" == 1 &&
        "${schema25_branch}" != "control" ) ]]; then
    capture_set_rotation_experiment=1
fi

launcher_pid=""
launcher_uid=""
launcher_starttime=""
external_capture_pid=""
external_capture_starttime=""
external_capture_complete=1
runner_final_success=0
external_error=""
external_metadata=""
external_mode=""
OBSERVER_PREFIX_SCAN_TOOL="${observer_prefix_scan_tool}"
OBSERVER_RUNNER_CLEANUP_DONE=0
OBSERVER_RUNNER_CLEANUP_RUNNING=0
OBSERVER_RUNNER_CLEANUP_STATUS=125
if [[ ! -f "${collision_lifecycle}" || -L "${collision_lifecycle}" ]]; then
    echo "Required collision-runner lifecycle helper is missing or symlinked." >&2
    exit 1
fi
source "${project_root}/scripts/observer-collision-runner-lifecycle.sh"
if [[ ! -f "${prelaunch_setup_helper}" || -L "${prelaunch_setup_helper}" ]]; then
    echo "Required collision prelaunch helper is missing or symlinked." >&2
    exit 1
fi
source "${prelaunch_setup_helper}"

expected_exe_hash="c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9"
expected_plugin_hash="400112f112e27d1388eca868a29a9205ccdd2e24b0884b52753ff2205c38c766"
# The schema-25 emitter is built from the current source chain. Historical
# schema22/23/24 captures remain bound to expected_plugin_hash above.
schema25_plugin_hash="d0a601f97bbac2699fdb1a0efe848474ec53e8e973f2d45fbc315b2d323e00be"
if [[ "${capture_owner_rotation_branch_triad}" == 1 ]]; then
    expected_plugin_hash="${schema25_plugin_hash}"
fi
expected_address_library_hash="c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"

for required in \
    "${proton_bin}" \
    "${wineserver_bin}" \
    "${wine64_bin}" \
    "${ntdll_unix_bin}" \
    "${ntdll_windows_bin}" \
    "${profile_attestor}" \
    "${observer_prefix_scan_tool}" \
    "${cleanup_evidence_writer}" \
    "${native_outcome_writer}" \
    "${collision_lifecycle}" \
    "${prelaunch_setup_writer}" \
    "${registry_query_validator}" \
    "${registry_transport_tool}" \
    "${capture_manifest_tool}" \
    "${capture_validation_tool}" \
    "${branch_patcher}" \
    "${schema25_summarizer_tool}"; do
    if [[ -z "${required}" || ! -e "${required}" ]]; then
        echo "Required file is missing: ${required}" >&2
        exit 1
    fi
done
for publisher_input in "${native_outcome_writer}" "${prelaunch_setup_writer}"; do
    publisher_canonical="$(realpath -e -- "${publisher_input}" 2>/dev/null || true)"
    if [[ -z "${publisher_canonical}" || "${publisher_canonical}" != "${publisher_input}" ||
        ! -f "${publisher_input}" || -L "${publisher_input}" ]]; then
        echo "Refusing to run: telemetry publisher input is not canonical and regular." >&2
        exit 1
    fi
done
if [[ "$(sha256sum "${native_outcome_writer}" | awk '{print $1}')" != "${native_outcome_writer_sha256}" ||
    "$(sha256sum "${prelaunch_setup_writer}" | awk '{print $1}')" != "${prelaunch_setup_writer_sha256}" ]]; then
    echo "Refusing to run: telemetry publisher source pin mismatch." >&2
    exit 1
fi
for tool_input in "${profile_attestor}" "${registry_transport_tool}" \
    "${registry_query_validator}" "${capture_manifest_tool}" \
    "${capture_validation_tool}" "${branch_patcher}" \
    "${schema25_summarizer_tool}"; do
    tool_canonical="$(realpath -e -- "${tool_input}" 2>/dev/null || true)"
    if [[ -z "${tool_canonical}" || "${tool_canonical}" != "${tool_input}" ||
        ! -f "${tool_input}" || -L "${tool_input}" ]]; then
        echo "Refusing to run: collision transport input is not canonical and regular." >&2
        exit 1
    fi
done
if [[ "${capture_owner_rotation_branch_triad}" == 1 &&
    "$(sha256sum "${branch_patcher}" | awk '{print $1}')" != "${branch_patcher_sha256}" ]]; then
    echo "Refusing to run: schema25 derivative patcher source pin mismatch." >&2
    exit 1
fi
if [[ "${capture_owner_rotation_branch_triad}" == 1 &&
    "$(sha256sum "${schema25_summarizer_tool}" | awk '{print $1}')" != "${expected_schema25_summarizer_sha256}" ]]; then
    echo "Refusing to run: schema25 summarizer source pin mismatch." >&2
    exit 1
fi
for profile_input in "${proton_bin}" "${wineserver_bin}" "${wine64_bin}" \
    "${ntdll_unix_bin}" "${ntdll_windows_bin}"; do
    profile_canonical="$(realpath -e -- "${profile_input}" 2>/dev/null || true)"
    if [[ -z "${profile_canonical}" || "${profile_canonical}" != "${profile_input}" ||
        ! -f "${profile_input}" || -L "${profile_input}" ]]; then
        echo "Refusing to run: selected Proton profile input is not canonical and regular." >&2
        exit 1
    fi
done
export OGC_SELECTED_PROTON_SCRIPT="${proton_bin}"
export OGC_SELECTED_PROTON_WINESERVER="${wineserver_bin}"
export OGC_SELECTED_PROTON_WINE64="${wine64_bin}"
export OGC_SELECTED_PROTON_NTDLL_UNIX="${ntdll_unix_bin}"
export OGC_SELECTED_PROTON_NTDLL_WINDOWS="${ntdll_windows_bin}"
export OGC_SELECTED_PROTON_PROFILE_ID="${selected_proton_profile_id}"
export OGC_SELECTED_PROTON_PROFILE_SHA256="${selected_proton_profile_sha256}"
proton_env=(
    env
    -u GRASS_ORACLE_PRIVATE_SET_ROTATION_ABI_OBSERVER
    -u GRASS_ORACLE_PRIVATE_SET_ROTATION_BRANCH_TRIAD
    -u GRASS_ORACLE_PRIVATE_SET_ROTATION_BRANCH
    -u GRASS_ORACLE_PRIVATE_SET_ROTATION_BRANCH_ROLE
    STEAM_COMPAT_DATA_PATH="${prefix_root}"
    WINEPREFIX="${prefix_pfx}"
    STEAM_COMPAT_CLIENT_INSTALL_PATH="${steam_client}"
    STEAM_COMPAT_APP_ID=489830
    SteamAppId=489830
    SteamGameId=489830
    PROTON_LOG=1
    PROTON_LOG_DIR="${proton_log_directory}"
    OGC_SELECTED_PROTON_PROFILE_ID="${selected_proton_profile_id}"
    OGC_SELECTED_PROTON_PROFILE_SHA256="${selected_proton_profile_sha256}"
    GRASS_ORACLE_MODE=collision-loader
    GRASS_ORACLE_COLLISION_MODEL="${model_path}"
    GRASS_ORACLE_PRIVATE_MOTION_WINDOW="${capture_motion_window}"
    GRASS_ORACLE_PRIVATE_SET_ROTATION_EXPERIMENT="${capture_set_rotation_experiment}"
    GRASS_ORACLE_PRIVATE_SET_ROTATION_TRACE_DISCRIMINATOR="${capture_owner_rotation_trace}"
    GRASS_ORACLE_PRIVATE_SET_ROTATION_M00_DISCRIMINATOR="${capture_owner_rotation_m00}"
    GRASS_ORACLE_PRIVATE_SET_ROTATION_BRANCH_TRIAD="${capture_owner_rotation_branch_triad}"
    GRASS_ORACLE_PRIVATE_SET_ROTATION_BRANCH="${schema25_branch}"
    GRASS_ORACLE_PRIVATE_SET_ROTATION_BRANCH_ROLE="${schema25_role}"
)
profile_attestation_status=0
observer_collision_prelaunch_profile_attestor --verify-only || \
    profile_attestation_status="$?"
if [[ "${profile_attestation_status}" != 0 ]]; then
    profile_attestation_child_status="${profile_attestation_status}"
    profile_attestation_reason="child-nonzero"
    if profile_attestation_reason="$(observer_collision_prelaunch_profile_failure_reason)"; then
        profile_attestation_child_status="null"
    elif [[ "${profile_attestation_status}" == 125 ]]; then
        profile_attestation_child_status="null"
        profile_attestation_reason="child-status-unavailable"
    fi
    profile_attestation_telemetry_status=0
    observer_collision_prelaunch_fail profile-attestation \
        "${profile_attestation_child_status}" "${profile_attestation_reason}" || {
        profile_attestation_writer_status="$?"
        if [[ "${profile_attestation_writer_status}" != 1 ]]; then
            profile_attestation_telemetry_status="${profile_attestation_writer_status}"
        fi
    }
    if [[ "${profile_attestation_telemetry_status}" != 0 ]]; then
        exit "${profile_attestation_telemetry_status}"
    fi
    exit 1
fi
if ! observer_collision_prelaunch_attest_registry_tools; then
    echo "Refusing to run: registry tool digest does not match the reviewed source." >&2
    exit 1
fi
if [[ "${capture_owner_rotation_branch_triad}" == 1 &&
    "${schema25_branch}" != "control" ]]; then
    if [[ -L "${branch_base_source}" || ! -f "${branch_base_source}" ||
        "$(sha256sum "${branch_base_source}" | awk '{print $1}')" != "${branch_base_hash}" ]]; then
        echo "Refusing to run: retained schema25 base source is missing or hash-mismatched." >&2
        exit 1
    fi
    if [[ -e "${controlled_trace_source}" || -L "${controlled_trace_source}" ]]; then
        if [[ ! -f "${controlled_trace_source}" ||
            "$(sha256sum "${controlled_trace_source}" | awk '{print $1}')" != "${controlled_trace_hash}" ]]; then
            echo "Refusing to run: retained schema25 derivative identity is mismatched." >&2
            exit 1
        fi
    else
        if ! python3 "${branch_patcher}" "${schema25_branch}" "${schema25_role}" \
            schema25-branch-triad ready "${branch_base_source}" "${controlled_trace_source}" \
            >/dev/null; then
            echo "Refusing to run: schema25 derivative creation failed closed." >&2
            exit 1
        fi
    fi
fi
if [[ "${prelaunch_setup_only}" != 1 ]]; then
    required_inputs=(
        "${source_game}"
        "${plugin_source}"
        "${address_library_source}"
    )
    if [[ "${prelaunch_staging_only}" != 1 ]]; then
        required_inputs+=(
            "${source_game}/SkyrimSE.exe"
            "${gamescope_bin}"
            "${headless_fixture_launcher}"
        )
    fi
    for required in "${required_inputs[@]}"; do
        if [[ -z "${required}" || ! -e "${required}" ]]; then
            echo "Required file is missing: ${required}" >&2
            exit 1
        fi
    done
    if [[ "${controlled_model_stage_mode}" == 1 &&
        ( ! -f "${controlled_trace_source}" || -L "${controlled_trace_source}" ) ]]; then
        echo "Refusing to run: controlled owner model source is missing or symlinked." >&2
        exit 1
    fi
fi
if [[ "${capture_loaded_window}" == 1 &&
    ( ! -f "${capture_window_tool}" || -L "${capture_window_tool}" ) ]]; then
    echo "Required external loaded-window capture tool is missing or unsafe." >&2
    exit 1
fi
if [[ "${diagnose_process_ownership}" == 1 &&
    ( ! -f "${ownership_diagnostic_tool}" || -L "${ownership_diagnostic_tool}" ) ]]; then
    echo "Required process-ownership diagnostic tool is missing or unsafe." >&2
    exit 1
fi

if [[ "${prelaunch_setup_only}" != 1 ]]; then
    if [[ -L "${source_game}" || ! -d "${source_game}" ]]; then
        echo "Refusing to run: source game root must be a real directory." >&2
        exit 1
    fi
    immutable_inputs=("${plugin_source}" "${address_library_source}")
    if [[ "${prelaunch_staging_only}" != 1 ]]; then
        immutable_inputs+=("${source_game}/SkyrimSE.exe")
    fi
    for immutable_input in "${immutable_inputs[@]}"; do
        if [[ -L "${immutable_input}" || ! -f "${immutable_input}" ]]; then
            echo "Refusing to run: immutable runtime input must be a regular non-symlink file: ${immutable_input}" >&2
            exit 1
        fi
    done
    if [[ "${controlled_model_stage_mode}" == 1 &&
        -L "${controlled_trace_source}" ]]; then
        echo "Refusing to run: controlled owner model source is a symlink." >&2
        exit 1
    fi
fi

actual_exe_hash=""
actual_address_library_hash=""
plugin_source_hash_before=""
if [[ "${prelaunch_setup_only}" != 1 ]]; then
    if [[ "${prelaunch_staging_only}" != 1 ]]; then
        actual_exe_hash="$(sha256sum "${source_game}/SkyrimSE.exe" | cut -d' ' -f1)"
        if [[ "${actual_exe_hash}" != "${expected_exe_hash}" ]]; then
            echo "Refusing to run: SkyrimSE.exe does not match audited 1.6.1170." >&2
            exit 1
        fi
    fi
    actual_address_library_hash="$(sha256sum "${address_library_source}" | cut -d' ' -f1)"
    if [[ "${actual_address_library_hash}" != "${expected_address_library_hash}" ]]; then
        echo "Refusing to run: Address Library does not match audited database." >&2
        exit 1
    fi
    plugin_source_hash_before="$(sha256sum "${plugin_source}" | cut -d' ' -f1)"
    if [[ "${plugin_source_hash_before}" != "${expected_plugin_hash}" ]]; then
        echo "Refusing to run: GrassOracle source does not match the audited build." >&2
        exit 1
    fi
    controlled_trace_hash_actual=""
    if [[ "${controlled_model_stage_mode}" == 1 ]]; then
        controlled_trace_hash_actual="$(sha256sum "${controlled_trace_source}" | cut -d' ' -f1)"
    fi
    if [[ "${controlled_model_stage_mode}" == 1 &&
        "${controlled_trace_hash_actual}" != "${controlled_trace_hash}" ]]; then
        echo "Refusing to run: controlled owner model source hash mismatch." >&2
        exit 1
    fi
fi

mkdir -m 700 -p "${prefix_root}" "${proton_log_directory}"
# From this point onward the terminal trap must leave a bounded body/cleanup/
# retention outcome.  Setup-only intentionally has no native outcome artifact.
if [[ "${prelaunch_setup_only}" != 1 ]]; then
    OBSERVER_NATIVE_OUTCOME_ENABLED=1
    observer_native_outcome_set_progress launch launch-failed
fi

if [[ "${prelaunch_setup_only}" == 1 ]]; then
    mkdir -m 700 -- "${overlay_game}"
else
    mkdir -m 700 -p "${overlay_game}/Data/SKSE/Plugins"
fi
prefix_root="$(realpath -e -- "${prefix_root}")"
overlay_game="$(realpath -e -- "${overlay_game}")"
if [[ "${prefix_root}" != "${runtime_root}/"* ||
        "${overlay_game}" != "${runtime_root}/"* ]]; then
    echo "Refusing to run: prefix or overlay escaped fresh runtime directory." >&2
    exit 1
fi
overlay_plugins_directory="${overlay_game}/Data/SKSE/Plugins"
if [[ "${prelaunch_setup_only}" != 1 ]]; then
    if [[ -L "${overlay_plugins_directory}" ||
        ! -d "${overlay_plugins_directory}" ]]; then
        echo "Refusing to run: overlay plugin directory is not a real directory." >&2
        exit 1
    fi
    overlay_plugins_directory_canonical="$(realpath -e -- "${overlay_plugins_directory}" 2>/dev/null || true)"
    if [[ -z "${overlay_plugins_directory_canonical}" ||
        "${overlay_plugins_directory_canonical}" != "${overlay_game}/Data/SKSE/Plugins" ||
        -L "${overlay_plugins_directory}" ]]; then
        echo "Refusing to run: overlay plugin directory escaped its canonical root." >&2
        exit 1
    fi
    overlay_plugins_directory="${overlay_plugins_directory_canonical}"
fi
overlay_plugin="${overlay_plugins_directory}/GrassOracle.dll"
overlay_address_library="${overlay_plugins_directory}/versionlib-1-6-1170-0.bin"
overlay_plugins_directory_device=""
overlay_plugins_directory_inode=""
if [[ "${prelaunch_setup_only}" != 1 ]]; then
    overlay_plugins_directory_device="$(stat -Lc '%d' "${overlay_plugins_directory}" 2>/dev/null || true)"
    overlay_plugins_directory_inode="$(stat -Lc '%i' "${overlay_plugins_directory}" 2>/dev/null || true)"
    if [[ ! "${overlay_plugins_directory_device}" =~ ^[0-9]+$ ||
        ! "${overlay_plugins_directory_inode}" =~ ^[1-9][0-9]*$ ]]; then
        echo "Refusing to run: overlay plugin directory identity could not be held." >&2
        exit 1
    fi
fi

record_external_failure()
{
    local reason="$1"
    if [[ -z "${external_error}" || -L "${external_error}" ]]; then
        return
    fi
    if [[ ! -s "${external_error}" ]]; then
        if [[ "${external_mode}" == "loaded-window" ]]; then
            printf 'external loaded-window capture failed: %s\n' "${reason}" >"${external_error}"
        else
            printf 'external process-ownership diagnostic failed: %s\n' "${reason}" >"${external_error}"
        fi
    fi
}
remove_external_artifacts()
{
    observer_cleanup_capture_transaction \
        "${capture_loaded_window}" "${diagnose_process_ownership}" \
        "${capture_directory}" "${external_capture_complete}" "${runner_final_success}"
}
prefix_setup_status=0
observer_collision_prelaunch_prefix_init || prefix_setup_status="$?"
if [[ "${prefix_setup_status}" != 0 ]]; then
    exit "${prefix_setup_status}"
fi
OBSERVER_PREFIX_INITIALIZED=1

steam_prefix="/var/home/luke/.local/share/Steam/steamapps/compatdata/489830"
steam_prefix_canonical="$(realpath -m -- "${steam_prefix}")"
prefix_pfx_canonical="$(realpath -e -- "${prefix_pfx}")"
runtime_root_canonical="$(realpath -e -- "${runtime_root}")"
if [[ "${runtime_root_canonical}" == "${steam_prefix_canonical}" ||
    "${runtime_root_canonical}" == "${steam_prefix_canonical}/"* ||
    "${steam_prefix_canonical}" == "${runtime_root_canonical}/"* ||
    "${prefix_pfx_canonical}" == "${steam_prefix_canonical}" ||
    "${prefix_pfx_canonical}" == "${steam_prefix_canonical}/"* ||
    "${steam_prefix_canonical}" == "${prefix_pfx_canonical}/"* ]]; then
    echo "Refusing to run: fresh runtime/prefix overlaps Steam's Skyrim prefix." >&2
    exit 1
fi
if [[ "${prefix_pfx_canonical}" != "${runtime_root_canonical}/"* ]]; then
    echo "Refusing to run: Proton prefix escaped fresh runtime directory." >&2
    exit 1
fi

if [[ -L "${documents}" || ! -d "${documents}" ]]; then
    echo "Refusing to run: dedicated Documents path is missing or a symlink." >&2
    exit 1
fi
documents_canonical="$(realpath -e -- "${documents}")"
if [[ "${documents_canonical}" != "${prefix_pfx_canonical}/"* ]]; then
    echo "Refusing to run: dedicated Documents path escaped the fresh prefix." >&2
    exit 1
fi

if ! observer_prefix_scope_is_safe \
    "${runtime_root_canonical}" "${prefix_root}" "${prefix_pfx_canonical}"; then
    echo "Refusing to run: dedicated process ownership scope could not be validated." >&2
    exit 1
fi

windows_overlay="Z:${overlay_game//\//\\}\\"
prelaunch_stage_status=0
observer_collision_prelaunch_registry_and_stage || prelaunch_stage_status="$?"
if [[ "${prelaunch_stage_status}" != 0 ]]; then
    exit "${prelaunch_stage_status}"
fi

if [[ "${prelaunch_setup_only}" == 1 ]]; then
    # Retention is a post-cleanup proof, not a substitute for cleanup.  Keep
    # this developer-only path on the same exact-prefix lifecycle boundary as
    # the full launcher: a successful setup artifact must not be published
    # while cleanup is still pending.
    if ! observer_runner_cleanup 0; then
        echo "Refusing to claim setup-only success: exact runtime-root cleanup failed." >&2
        exit 1
    fi
    if ! observer_finalize_collision_retention_once; then
        echo "Refusing to claim setup-only success: exact runtime-root retention failed." >&2
        exit 1
    fi
    runner_final_success=1
    trap - EXIT INT TERM
    echo "Collision loader prelaunch setup completed: ${capture_directory}"
    exit 0
fi

if [[ "${prelaunch_staging_only}" == 1 ]]; then
    if ! observer_complete_collision_staging_only; then
        echo "Refusing to claim prelaunch staging-only success: cleanup or retention proof failed." >&2
        exit 1
    fi
    exit 0
fi

(
    export STEAM_COMPAT_DATA_PATH="${prefix_root}"
    export WINEPREFIX="${prefix_pfx}"
    cd "${overlay_game}"
    observer_exec_without_sensitive_fds "${gamescope_bin}" \
        --backend headless --output-width 854 --output-height 480 \
        --nested-width 854 --nested-height 480 --nested-refresh 30 -- \
        "${proton_env[@]}" bash "${headless_fixture_launcher}" \
        "${profile_attestor}" "${expected_profile_attestor_sha256}" \
        "${overlay_game}" "${log_file}"
) >"${capture_directory}/gamescope.log" 2>&1 &
launcher_pid="$!"
launcher_uid="$(stat -c '%u' "/proc/${launcher_pid}" 2>/dev/null || true)"
launcher_starttime="$(observer_process_starttime "${launcher_pid}" || true)"
if [[ "${launcher_uid}" =~ ^[0-9]+$ &&
    "${launcher_starttime}" =~ ^[0-9]+$ ]]; then
    observer_prefix_verify_identity "${launcher_pid}" "${launcher_starttime}" || true
fi
if [[ ! "${launcher_uid}" =~ ^[0-9]+$ ||
    ! "${launcher_starttime}" =~ ^[0-9]+$ ]]; then
    echo "Launcher identity could not be captured; cleanup will preserve evidence if it remains live." >&2
fi
observer_native_outcome_set_progress native-log native-log-missing

if [[ "${capture_loaded_window}" == 1 || "${diagnose_process_ownership}" == 1 ]]; then
    external_capture_complete=0
    if [[ "${capture_loaded_window}" == 1 ]]; then
        external_mode="loaded-window"
        external_metadata="${capture_directory}/LoadedCodeWindow.json"
        external_error="${capture_directory}/LoadedCodeWindow.error"
    else
        external_mode="process-ownership"
        external_metadata="${capture_directory}/ProcessOwnership.json"
        external_error="${capture_directory}/ProcessOwnership.error"
    fi
    if [[ -e "${external_metadata}" || -L "${external_metadata}" ||
        -e "${external_error}" || -L "${external_error}" ]]; then
        echo "Refusing to capture: external metadata output already exists." >&2
        record_external_failure "observer output already exists"
    elif [[ "${capture_loaded_window}" == 1 ]]; then
        (
        export STEAM_COMPAT_DATA_PATH="${prefix_root}"
        export WINEPREFIX="${prefix_pfx}"
        observer_exec_without_sensitive_fds python3 "${capture_window_tool}" \
            --launcher-pid "${launcher_pid}" \
            --overlay-root "${overlay_game}" \
            --image "${overlay_game}/SkyrimSE.exe" \
            --expected-image-sha256 "${actual_exe_hash}" \
            --target-rva "${loaded_window_target_rva}" \
            --window-size 4096 \
            --private-root "${captures_private_root}" \
            --capture-directory "${capture_directory}" \
            --metadata-file "${external_metadata}" \
            --prefix-root "${prefix_root}" \
            --launcher-uid "${launcher_uid}" \
            --launcher-starttime "${launcher_starttime}" \
            --wait-seconds 90 \
            > /dev/null 2> "${external_error}"
        ) &
        external_capture_pid="$!"
    else
        (
        export STEAM_COMPAT_DATA_PATH="${prefix_root}"
        export WINEPREFIX="${prefix_pfx}"
        observer_exec_without_sensitive_fds python3 "${ownership_diagnostic_tool}" \
            --launcher-pid "${launcher_pid}" \
            --launcher-uid "${launcher_uid}" \
            --launcher-starttime "${launcher_starttime}" \
            --overlay-root "${overlay_game}" \
            --image "${overlay_game}/SkyrimSE.exe" \
            --expected-image-sha256 "${actual_exe_hash}" \
            --target-rva 0x0B21760 \
            --private-root "${captures_private_root}" \
            --capture-directory "${capture_directory}" \
            --metadata-file "${external_metadata}" \
            --prefix-root "${prefix_root}" \
            --wait-seconds 90 \
            --sample-interval 0.1 \
            > /dev/null 2> "${external_error}"
        ) &
        external_capture_pid="$!"
    fi
    external_capture_starttime="$(observer_process_starttime "${external_capture_pid}" || true)"
    if [[ "${external_capture_starttime}" =~ ^[0-9]+$ ]]; then
        observer_prefix_verify_identity \
            "${external_capture_pid}" "${external_capture_starttime}" || true
    else
        record_external_failure "observer identity could not be captured"
    fi
fi

capture_complete=0
for _ in $(seq 1 120); do
    if [[ -f "${log_file}" ]] &&
       grep -q "Collision loader capture complete" "${log_file}"; then
        capture_complete=1
        break
    fi
    if ! kill -0 "${launcher_pid}" 2>/dev/null; then
        break
    fi
    sleep 1
done

if [[ "${capture_loaded_window}" == 1 || "${diagnose_process_ownership}" == 1 ]]; then
    if [[ -n "${external_capture_pid}" ]]; then
        for _ in $(seq 1 950); do
            if ! kill -0 "${external_capture_pid}" 2>/dev/null; then
                break
            fi
            sleep 0.1
        done
        observer_timeout_reason=""
        if kill -0 "${external_capture_pid}" 2>/dev/null; then
            observer_timeout_reason="observer timed out; exact-prefix pidfd cleanup was deferred"
        fi
        observer_wait_and_escalate "${external_capture_pid}" 20 || true
        observer_rc="${OBSERVER_WAIT_STATUS}"
        if [[ "${observer_timeout_reason}" != "" ]]; then
            record_external_failure "${observer_timeout_reason}"
        fi
        if [[ "${OBSERVER_WAIT_REAPED:-0}" == 1 ]]; then
            external_capture_pid=""
            external_capture_starttime=""
        fi
        if [[ "${observer_timeout_reason}" == "" && "${observer_rc}" != 0 ]]; then
            record_external_failure "observer exited without a verified window (status ${observer_rc})"
        fi
        if [[ "${observer_rc}" == 0 &&
            -f "${external_metadata}" && ! -L "${external_metadata}" && -s "${external_metadata}" &&
            ( "${capture_loaded_window}" == 0 ||
              ( -f "${capture_directory}/${loaded_window_leaf}" &&
                ! -L "${capture_directory}/${loaded_window_leaf}" &&
                -s "${capture_directory}/${loaded_window_leaf}" ) ) ]]; then
            external_capture_complete=1
        else
            if [[ "${capture_loaded_window}" == 1 ]]; then
                record_external_failure "observer did not produce both verified artifacts"
            else
                record_external_failure "observer did not produce the verified metadata artifact"
            fi
        fi
    fi
fi

if ! cleanup 0; then
    echo "Collision loader cleanup could not prove exact dedicated-prefix quiescence; runtime evidence was preserved at ${capture_directory}." >&2
    exit 1
fi
if [[ "${capture_complete}" != 1 ]]; then
    observer_native_outcome_set_progress native-log native-log-missing
    echo "Collision loader did not report a complete capture." >&2
    echo "Private diagnostics: ${capture_directory}" >&2
    exit 1
fi
plugin_source_hash_after="$(sha256sum "${plugin_source}" | cut -d' ' -f1)"
overlay_plugin_hash_after="$(sha256sum "${overlay_plugin}" | cut -d' ' -f1)"
overlay_address_library_hash_after="$(sha256sum "${overlay_address_library}" | cut -d' ' -f1)"
if [[ "${plugin_source_hash_after}" != "${expected_plugin_hash}" ||
    "${overlay_plugin_hash_after}" != "${expected_plugin_hash}" ||
    "${overlay_address_library_hash_after}" != "${expected_address_library_hash}" ||
    "${plugin_source_hash_after}" != "${plugin_source_hash_before}" ||
    "${overlay_address_library_hash_after}" != "${actual_address_library_hash}" ]]; then
    observer_native_outcome_set_progress publication publication-failed
    echo "Refusing to store capture: audited plugin or Address Library hash changed during run." >&2
    observer_finalize_collision_retention_for_refusal
    exit 1
fi

observer_native_outcome_set_progress publication publication-failed
if ! observer_collision_prelaunch_run_verified_transport \
    "${capture_manifest_tool}" "${expected_capture_manifest_sha256}" \
    "${capture_directory_fd} ${runtime_directory_fd}" \
    "${capture_directory_fd}" "${capture_directory_device}" \
    "${capture_directory_inode}" "${runtime_directory_fd}" \
    "${runtime_directory_device}" "${runtime_directory_inode}" \
    "${plugin_source_hash_after}" "${overlay_plugin_hash_after}" \
    "${overlay_address_library_hash_after}" \
    >/dev/null 2>&1; then
    observer_native_outcome_set_progress publication publication-failed
    echo "Refusing to publish capture: descriptor-bound artifact/manifest transaction failed." >&2
    exit 1
fi
if [[ "${capture_loaded_window}" == 1 &&
    "${external_capture_complete}" != 1 ]]; then
    if [[ -e "${capture_directory}/LoadedCodeWindow.json" ||
        -e "${capture_directory}/${loaded_window_leaf}" ||
        -L "${capture_directory}/LoadedCodeWindow.json" ||
        -L "${capture_directory}/${loaded_window_leaf}" ]]; then
        record_external_failure "failed transaction left an unexpected artifact"
        remove_external_artifacts
    fi
    echo "External loaded-window capture did not complete." >&2
    echo "Private diagnostics: ${capture_directory}" >&2
    exit 1
fi
if [[ "${diagnose_process_ownership}" == 1 &&
    "${external_capture_complete}" != 1 ]]; then
    if [[ -e "${capture_directory}/ProcessOwnership.json" ||
        -L "${capture_directory}/ProcessOwnership.json" ]]; then
        record_external_failure "failed transaction left an unexpected artifact"
        remove_external_artifacts
    fi
    echo "Process-ownership diagnostic did not complete." >&2
    echo "Private diagnostics: ${capture_directory}" >&2
    exit 1
fi

if ! observer_collision_prelaunch_run_verified_transport \
    "${capture_validation_tool}" "${expected_capture_validation_sha256}" \
    "${capture_directory_fd}" \
    "${capture_directory_fd}" "${capture_directory_device}" \
    "${capture_directory_inode}" "${model_path}" \
    "${capture_motion_window}" "${capture_set_rotation_experiment}" \
    "${capture_owner_rotation_trace}" \
    "${capture_owner_rotation_m00}" \
    "${schema25_branch:-none}" \
    "${schema25_role:-none}" \
    >/dev/null 2>&1; then
    observer_native_outcome_set_progress native-log native-log-refused
    if [[ "${capture_owner_rotation_branch_triad}" == 1 ]]; then
        echo "Refusing to store capture: descriptor-bound schema-25 validation failed." >&2
    else
        echo "Refusing to store capture: descriptor-bound schema-22/schema-23/schema-24 validation failed." >&2
    fi
    observer_finalize_collision_retention_for_refusal
    exit 1
fi

if ! observer_finalize_collision_retention_once; then
    echo "Refusing to claim success: exact zero-process proof or runtime-root retention failed." >&2
    exit 1
fi
runner_final_success=1
if ! observer_write_native_outcome 0 0 0; then
    echo "Refusing to claim success: native-run outcome could not be published." >&2
    exit 125
fi
trap - EXIT INT TERM

echo "Collision loader capture completed: ${capture_directory}"
