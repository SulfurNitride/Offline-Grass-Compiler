#!/usr/bin/env bash
set -euo pipefail

if [[ "$#" != 2 && "$#" != 3 ]]; then
    echo "usage: run-oracle-collision-isolated.sh RELATIVE-MESH-PATH CAPTURE-DIRECTORY [--capture-loaded-window|--capture-motion-set-rotation-window|--capture-motion-set-rotation-experiment|--capture-motion-set-rotation-abi-observer|--diagnose-process-ownership]" >&2
    exit 2
fi

capture_loaded_window=0
diagnose_process_ownership=0
capture_motion_window=0
capture_motion_experiment=0
capture_motion_abi_observer=0
loaded_window_target_rva="0x0B21760"
loaded_window_leaf="loaded-window-00B21760.bin"
if [[ "$#" == 3 ]]; then
    case "$3" in
        --capture-loaded-window) capture_loaded_window=1 ;;
        --capture-motion-set-rotation-window)
            capture_motion_window=1
            ;;
        --capture-motion-set-rotation-experiment)
            capture_motion_experiment=1
            ;;
        --capture-motion-set-rotation-abi-observer)
            capture_motion_abi_observer=1
            capture_motion_experiment=1
            ;;
        --diagnose-process-ownership) diagnose_process_ownership=1 ;;
        *)
            echo "Refusing to run: unknown optional capture mode." >&2
            exit 2
            ;;
    esac
fi

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "${project_root}/scripts/observer-process-lifecycle.sh"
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
mkdir -- "${capture_directory_candidate}"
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
mkdir -- "${runtime_root}"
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
steam_client="/var/home/luke/.local/share/Steam"
plugin_source="${project_root}/build/GrassOracle.dll"
address_library_source="/var/home/luke/Games/Skyrim Modded/mods/Address Library for SKSE Plugins/SKSE/Plugins/versionlib-1-6-1170-0.bin"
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
OBSERVER_PREFIX_INITIALIZED=0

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
cleanup()
{
    observer_runner_cleanup "$@"
}
observer_handle_signal()
{
    local exit_status="$1"
    if ! cleanup 1 >/dev/null 2>&1; then
        echo "Collision loader signal cleanup failed; runtime evidence was preserved at ${capture_directory}." >&2
    fi
    trap - EXIT INT TERM
    exit "${exit_status}"
}
observer_exit_cleanup()
{
    local body_status="$?"
    if ! cleanup 1 >/dev/null 2>&1; then
        echo "Collision loader EXIT cleanup failed; runtime evidence was preserved at ${capture_directory}." >&2
        if [[ "${body_status}" == 0 ]]; then
            exit 1
        fi
    fi
    return "${body_status}"
}
trap 'observer_exit_cleanup' EXIT
trap 'observer_handle_signal 130' INT
trap 'observer_handle_signal 143' TERM

expected_exe_hash="c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9"
expected_address_library_hash="c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"

for required in \
    "${source_game}/SkyrimSE.exe" \
    "${gamescope_bin}" \
    "${headless_fixture_launcher}" \
    "${proton_bin}" \
    "${wineserver_bin}" \
    "${observer_prefix_scan_tool}" \
    "${plugin_source}" \
    "${address_library_source}"; do
    if [[ -z "${required}" || ! -e "${required}" ]]; then
        echo "Required file is missing: ${required}" >&2
        exit 1
    fi
done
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

for immutable_input in \
    "${source_game}/SkyrimSE.exe" \
    "${plugin_source}" \
    "${address_library_source}"; do
    if [[ -L "${immutable_input}" || ! -f "${immutable_input}" ]]; then
        echo "Refusing to run: immutable runtime input must be a regular non-symlink file: ${immutable_input}" >&2
        exit 1
    fi
done

if pgrep -af 'SkyrimSE\.exe|skse64_loader\.exe' >/dev/null 2>&1; then
    echo "Refusing to run while an existing Skyrim process is present." >&2
    exit 1
fi

actual_exe_hash="$(sha256sum "${source_game}/SkyrimSE.exe" | cut -d' ' -f1)"
if [[ "${actual_exe_hash}" != "${expected_exe_hash}" ]]; then
    echo "Refusing to run: SkyrimSE.exe does not match audited 1.6.1170." >&2
    exit 1
fi
actual_address_library_hash="$(sha256sum "${address_library_source}" | cut -d' ' -f1)"
if [[ "${actual_address_library_hash}" != "${expected_address_library_hash}" ]]; then
    echo "Refusing to run: Address Library does not match audited database." >&2
    exit 1
fi
plugin_source_hash_before="$(sha256sum "${plugin_source}" | cut -d' ' -f1)"

mkdir -p \
    "${prefix_root}" \
    "${overlay_game}/Data/SKSE/Plugins" \
    "${proton_log_directory}"
prefix_root="$(realpath -e -- "${prefix_root}")"
overlay_game="$(realpath -e -- "${overlay_game}")"
if [[ "${prefix_root}" != "${runtime_root}/"* ||
        "${overlay_game}" != "${runtime_root}/"* ]]; then
    echo "Refusing to run: prefix or overlay escaped fresh runtime directory." >&2
    exit 1
fi

proton_env=(
    env
    STEAM_COMPAT_DATA_PATH="${prefix_root}"
    WINEPREFIX="${prefix_pfx}"
    STEAM_COMPAT_CLIENT_INSTALL_PATH="${steam_client}"
    STEAM_COMPAT_APP_ID=489830
    SteamAppId=489830
    SteamGameId=489830
    PROTON_LOG=1
    PROTON_LOG_DIR="${proton_log_directory}"
    GRASS_ORACLE_MODE=collision-loader
    GRASS_ORACLE_COLLISION_MODEL="${model_path}"
    GRASS_ORACLE_PRIVATE_MOTION_WINDOW="${capture_motion_window}"
    GRASS_ORACLE_PRIVATE_SET_ROTATION_EXPERIMENT="${capture_motion_experiment}"
    GRASS_ORACLE_PRIVATE_SET_ROTATION_ABI_OBSERVER="${capture_motion_abi_observer}"
)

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
if [[ ! -d "${prefix_pfx}" ]]; then
    "${proton_env[@]}" "${proton_bin}" run cmd.exe /c exit
fi
if [[ ! -d "${prefix_pfx}" || -L "${prefix_pfx}" ]]; then
    echo "Refusing to run: dedicated Proton prefix was not initialized safely." >&2
    exit 1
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
"${proton_env[@]}" "${proton_bin}" run reg.exe add \
    'HKLM\Software\Wow6432Node\Bethesda Softworks\Skyrim Special Edition' \
    /v 'installed path' /t REG_SZ /d "${windows_overlay}" /f >/dev/null

while IFS= read -r -d '' source_entry; do
    entry_name="$(basename "${source_entry}")"
    case "${entry_name}" in
        Data|d3dx9_42.dll|d3dx9_42.log|flowchartx64.dll|Debug.log|imgui.ini|VFSIndexer.log|VFSIndexer-requests.tsv|vkd3d-proton.cache.write)
            continue
            ;;
    esac
    destination="${overlay_game}/${entry_name}"
    if [[ ! -e "${destination}" && ! -L "${destination}" ]]; then
        ln -s "${source_entry}" "${destination}"
    fi
done < <(find "${source_game}" -mindepth 1 -maxdepth 1 -print0)

while IFS= read -r -d '' source_entry; do
    entry_name="$(basename "${source_entry}")"
    if [[ "${entry_name}" == "SKSE" ]]; then
        continue
    fi
    destination="${overlay_game}/Data/${entry_name}"
    if [[ ! -e "${destination}" && ! -L "${destination}" ]]; then
        ln -s "${source_entry}" "${destination}"
    fi
done < <(find "${source_game}/Data" -mindepth 1 -maxdepth 1 -print0)

cmake -E copy_if_different \
    "${plugin_source}" \
    "${overlay_game}/Data/SKSE/Plugins/GrassOracle.dll"
cmake -E copy_if_different \
    "${address_library_source}" \
    "${overlay_game}/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin"
overlay_plugin="${overlay_game}/Data/SKSE/Plugins/GrassOracle.dll"
overlay_address_library="${overlay_game}/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin"
if [[ -L "${overlay_plugin}" || ! -f "${overlay_plugin}" ||
    -L "${overlay_address_library}" || ! -f "${overlay_address_library}" ||
    "$(sha256sum "${overlay_plugin}" | cut -d' ' -f1)" != "${plugin_source_hash_before}" ||
    "$(sha256sum "${overlay_address_library}" | cut -d' ' -f1)" != "${actual_address_library_hash}" ]]; then
    echo "Refusing to run: isolated plugin or Address Library copy failed hash verification." >&2
    exit 1
fi
cmake -E remove -f \
    "${overlay_game}/Data/SKSE/Plugins/NGIO-NG.dll" \
    "${overlay_game}/Data/SKSE/Plugins/GrassControl.ini" \
    "${overlay_game}/PrecacheGrass.txt"
cmake -E remove_directory "${overlay_game}/Data/Grass"
mkdir -p "${overlay_game}/Data/Grass" "${ini_directory}" "${ini_directory}/SKSE" "${oracle_log_directory}"
cmake -E copy_if_different \
    "${project_root}/config/test/Skyrim.ini" "${ini_directory}/Skyrim.ini"
cmake -E copy_if_different \
    "${project_root}/config/test/SkyrimPrefs.ini" "${ini_directory}/SkyrimPrefs.ini"
cmake -E remove -f "${log_file}"

(
    export STEAM_COMPAT_DATA_PATH="${prefix_root}"
    export WINEPREFIX="${prefix_pfx}"
    cd "${overlay_game}"
    "${gamescope_bin}" \
        --backend headless --output-width 854 --output-height 480 \
        --nested-width 854 --nested-height 480 --nested-refresh 30 -- \
        "${proton_env[@]}" bash "${headless_fixture_launcher}" \
        "${proton_bin}" "${overlay_game}" "${log_file}"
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
        exec python3 "${capture_window_tool}" \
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
        exec python3 "${ownership_diagnostic_tool}" \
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
if [[ -f "${log_file}" ]]; then
    cmake -E copy "${log_file}" "${capture_directory}/GrassOracle.log"
fi
cmake -E copy_if_different \
    "${ini_directory}/Skyrim.ini" "${capture_directory}/Skyrim.ini"
cmake -E copy_if_different \
    "${ini_directory}/SkyrimPrefs.ini" "${capture_directory}/SkyrimPrefs.ini"

if [[ "${capture_complete}" != 1 ]]; then
    echo "Collision loader did not report a complete capture." >&2
    echo "Private diagnostics: ${capture_directory}" >&2
    exit 1
fi
if [[ "${capture_motion_window}" == 1 ]] &&
    { [[ "$(grep -Ec 'Private motion SetRotation \+0x[0-9A-F]{3}: [0-9A-F]{32}' "${capture_directory}/GrassOracle.log" || true)" != 16 ]] ||
      [[ "$(grep -Ec 'Private motion SetRotation target \+0x[0-9A-F]{3}: [0-9A-F]{32}' "${capture_directory}/GrassOracle.log" || true)" != 16 ]] ||
      [[ "$(grep -Ec 'Private motion SetRotation quaternion helper \+0x[0-9A-F]{3}: [0-9A-F]{32}' "${capture_directory}/GrassOracle.log" || true)" != 16 ]]; }; then
    echo "Private motion SetRotation window did not complete." >&2
    echo "Private diagnostics: ${capture_directory}" >&2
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

capture_status_matches="$(grep -o '"event":"collision-loader-capture","status":"[^"]*"' \
    "${capture_directory}/GrassOracle.log" || true)"
capture_status_count="$(printf '%s\n' "${capture_status_matches}" | sed '/^$/d' | wc -l)"
capture_status="$(printf '%s\n' "${capture_status_matches}" |
    sed -n '1s/.*"status":"\([^"]*\)".*/\1/p')"
if [[ "${capture_status_count}" != 1 ]]; then
    echo "Refusing to store capture: expected exactly one collision capture record." >&2
    observer_finalize_runtime_root_retained || true
    exit 1
fi
case "${capture_status}" in
    unsupported-type|unreadable|truncated|mutation)
        ;;
    ready)
        capsule_ready_count="$(grep -Ec \
            '"schema":20,"event":"collision-loader-capture","status":"ready".*"native_root_shape_vtable_match":"hkpCapsuleShape".*"collision_owner_transforms_present":true.*"native_rigid_motion_transform_present":true.*"native_rigid_motion_quaternions_present":true.*"native_capsule_fields_present":true.*"native_capsule_aabbs_present":true.*"native_capsule_distinguishing_aabb_present":true.*"native_capsule_rays_present":true.*"semantic_digest":"[0-9a-f]{64}"' \
            "${capture_directory}/GrassOracle.log" || true)"
        if [[ "${capsule_ready_count}" != 1 ]]; then
            echo "Refusing to store capture: ready status lacks the schema-20 exact fixture contract." >&2
            observer_finalize_runtime_root_retained || true
            exit 1
        fi
        if [[ "${model_path}" == "meshes/landscape/trees/treepineforest04.nif" ]] &&
            ! grep -Eq '"native_rigid_motion_set_rotation_target_present":true.*"native_rigid_motion_set_rotation_slot_rva":[1-9][0-9]*.*"native_rigid_motion_set_rotation_resolved_rva":[1-9][0-9]*' \
                "${capture_directory}/GrassOracle.log"; then
            echo "Refusing to store capture: pine04 lacks the schema-20 SetRotation target contract." >&2
            observer_finalize_runtime_root_retained || true
            exit 1
        fi
        if [[ "${model_path}" == "meshes/landscape/trees/treepineforest04.nif" ]] &&
            ! grep -Eq '"native_rigid_motion_set_rotation_quaternion_helper_present":true.*"native_rigid_motion_set_rotation_quaternion_helper_rva":11049840.*"native_rigid_motion_set_rotation_quaternion_helper_call_rva":12477950.*"native_rigid_motion_set_rotation_quaternion_helper_closure_count":[1-8]' \
                "${capture_directory}/GrassOracle.log"; then
            echo "Refusing to store capture: pine04 lacks the schema-20 quaternion-helper identity contract." >&2
            observer_finalize_runtime_root_retained || true
            exit 1
        fi
        if [[ "${capture_motion_experiment}" == 1 ]] &&
            ! grep -Eq '"native_rigid_motion_set_rotation_experiment_present":true.*"native_rigid_motion_set_rotation_experiment_observation_kind":"verified-set-rotation-output".*"native_rigid_motion_set_rotation_experiment_sample_count":13' \
                "${capture_directory}/GrassOracle.log"; then
            echo "Refusing to store capture: pine04 lacks the complete schema-20 SetRotation experiment contract." >&2
            observer_finalize_runtime_root_retained || true
            exit 1
        fi
        if [[ "${capture_motion_experiment}" == 1 ]] &&
            ! python3 -c \
                'import sys; from pathlib import Path; import tools.summarize_collision_capture as s; s.normalized_fields(s.read_record(Path(sys.argv[1])))' \
                "${capture_directory}/GrassOracle.log"; then
            echo "Refusing to store capture: SetRotation experiment failed normalized validation." >&2
            observer_finalize_runtime_root_retained || true
            exit 1
        fi
        if [[ "${capture_motion_abi_observer}" == 1 ]] &&
            ! grep -Eq '"native_rigid_motion_set_rotation_abi_observer_present":true.*"native_rigid_motion_set_rotation_abi_observer_observation_kind":"verified-set-rotation-helper-entry-exit".*"native_rigid_motion_set_rotation_abi_observer_sample_count":13.*"native_rigid_motion_set_rotation_abi_observer_entry_accepted_count":13.*"native_rigid_motion_set_rotation_abi_observer_post_accepted_count":13.*"native_rigid_motion_set_rotation_abi_observer_entry_site_rva":11049840.*"native_rigid_motion_set_rotation_abi_observer_post_site_rva":12477955.*"native_rigid_motion_set_rotation_abi_observer_expected_return_rva":12477955' \
                "${capture_directory}/GrassOracle.log"; then
            echo "Refusing to store capture: ABI observer did not produce the complete accepted-entry/exit contract." >&2
            observer_finalize_runtime_root_retained || true
            exit 1
        fi
        if [[ "${capture_motion_abi_observer}" == 1 ]] &&
            ! python3 -c \
                'import sys; from pathlib import Path; import tools.summarize_collision_capture as s; r=s.read_record(Path(sys.argv[1])); s.normalized_fields(r)' \
                "${capture_directory}/GrassOracle.log"; then
            echo "Refusing to store capture: ABI observer failed normalized validation." >&2
            observer_finalize_runtime_root_retained || true
            exit 1
        fi
        ;;
    *)
        echo "Refusing to store capture: unsupported evidence status '${capture_status}'." >&2
        observer_finalize_runtime_root_retained || true
        exit 1
        ;;
esac

plugin_source_hash_after="$(sha256sum "${plugin_source}" | cut -d' ' -f1)"
overlay_plugin_hash_after="$(sha256sum "${overlay_plugin}" | cut -d' ' -f1)"
overlay_address_library_hash_after="$(sha256sum "${overlay_address_library}" | cut -d' ' -f1)"
if [[ "${plugin_source_hash_after}" != "${plugin_source_hash_before}" ||
    "${overlay_plugin_hash_after}" != "${plugin_source_hash_before}" ||
    "${overlay_address_library_hash_after}" != "${actual_address_library_hash}" ]]; then
    echo "Refusing to store capture: plugin or Address Library hash changed during run." >&2
    observer_finalize_runtime_root_retained || true
    exit 1
fi

sha256sum \
    "${capture_directory}/GrassOracle.log" \
    "${capture_directory}/Skyrim.ini" \
    "${capture_directory}/SkyrimPrefs.ini" \
    >"${capture_directory}/SHA256SUMS"
printf '%s  %s\n' \
    "${plugin_source_hash_before}" "GrassOracle.dll.source" \
    "${overlay_plugin_hash_after}" "GrassOracle.dll.overlay" \
    "${actual_address_library_hash}" "versionlib-1-6-1170-0.bin.source-overlay" \
    >>"${capture_directory}/SHA256SUMS"
if [[ "${capture_loaded_window}" == 1 ]]; then
    sha256sum \
        "${capture_directory}/LoadedCodeWindow.json" \
        "${capture_directory}/${loaded_window_leaf}" \
        >>"${capture_directory}/SHA256SUMS"
elif [[ "${diagnose_process_ownership}" == 1 ]]; then
    sha256sum "${capture_directory}/ProcessOwnership.json" \
        >>"${capture_directory}/SHA256SUMS"
fi
if ! observer_finalize_runtime_root_retained; then
    echo "Refusing to claim success: exact zero-process proof or runtime-root retention failed." >&2
    exit 1
fi
runner_final_success=1
trap - EXIT INT TERM

echo "Collision loader capture completed: ${capture_directory}"
