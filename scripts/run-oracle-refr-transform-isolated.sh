#!/usr/bin/env bash
set -euo pipefail
umask 077

if [[ "$#" != 1 ]]; then
    echo "usage: run-oracle-refr-transform-isolated.sh CAPTURE-DIRECTORY" >&2
    exit 2
fi

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
security_tool="${project_root}/tools/refr_transform_runner_security.py"
security()
{
    python3 "${security_tool}" "$@"
}
source_game="${project_root}/Skyrim Special Edition"
captures_root="${project_root}/captures/private"
capture_input="$1"
case "${capture_input}" in
    /*) capture_candidate="${capture_input}" ;;
    *) capture_candidate="${PWD}/${capture_input}" ;;
esac
capture_parent="$(realpath -e -- "$(dirname -- "${capture_candidate}")" 2>/dev/null || true)"
capture_leaf="$(basename -- "${capture_candidate}")"
captures_root="$(realpath -e -- "${captures_root}")"
security check-dir "${captures_root}"
captures_root_snapshot="$(security snapshot-dir "${captures_root}")"
if [[ "${capture_parent}" != "${captures_root}" || -z "${capture_leaf}" ||
    "${capture_leaf}" == "." || "${capture_leaf}" == ".." ||
    "${capture_leaf}" == */* || -e "${capture_candidate}" ||
    -L "${capture_candidate}" ]]; then
    echo "Refusing to run: capture directory must be a new child of captures/private." >&2
    exit 1
fi
capture_directory_snapshot="$(security create-dir "${captures_root}" "${capture_leaf}" "${captures_root_snapshot}")"
capture_directory="$(realpath -e -- "${capture_candidate}")"
security verify-dir "${captures_root}" "${captures_root_snapshot}"

if [[ ! -d "${project_root}/runtime/private" ||
    -L "${project_root}/runtime/private" ]]; then
    echo "Refusing to run: runtime/private must be a real directory." >&2
    exit 1
fi
runtime_private="$(realpath -e -- "${project_root}/runtime/private")"
security check-dir "${runtime_private}"
runtime_private_snapshot="$(security snapshot-dir "${runtime_private}")"
run_id="$(date -u +%Y%m%dT%H%M%SZ)-$$"
runtime_root="${runtime_private}/refr-transform-${run_id}"
if [[ -e "${runtime_root}" || -L "${runtime_root}" ]]; then
    echo "Refusing to run: fresh runtime directory already exists." >&2
    exit 1
fi
runtime_root_snapshot="$(security create-dir "${runtime_private}" "refr-transform-${run_id}" "${runtime_private_snapshot}")"
runtime_root="$(realpath -e -- "${runtime_root}")"
if [[ "${runtime_root}" != "${runtime_private}/"* ||
    "$(dirname -- "${runtime_root}")" != "${runtime_private}" ]]; then
    echo "Refusing to run: runtime directory escaped runtime/private." >&2
    exit 1
fi

prefix_root="${runtime_root}/compatdata"
prefix_pfx="${prefix_root}/pfx"
overlay_game="${runtime_root}/game-overlay"
proton_root="/var/home/luke/.local/share/Steam/steamapps/common/Proton 10.0"
proton_bin="${proton_root}/proton"
wineserver_bin="${proton_root}/files/bin/wineserver"
steam_client="/var/home/luke/.local/share/Steam"
plugin_source="${project_root}/build/GrassOracle.dll"
address_default="${runtime_private}/game-overlay/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin"
address_source="${GRASS_ORACLE_ADDRESS_LIBRARY_SOURCE:-${address_default}}"
gamescope_bin="$(command -v gamescope || true)"
launcher="${project_root}/scripts/launch-headless-fixture.sh"
timeout_bin="$(command -v timeout || true)"
process_cleanup_complete=1
runtime_cleanup_complete=0
finalization_started=0
finalization_done=0
termination_reason=""
# Defaults keep the EXIT trap diagnostic-safe if a bounded preflight refusal
# happens before the launch-specific paths and identities are initialized.
exe_hash=""
address_hash=""
documents=""
ini_directory=""
gamescope_output_file="${runtime_root}/gamescope-output.log"
gamescope_log="${capture_directory}/gamescope.log"
oracle_log_max_bytes=16777216
oracle_log_path=""
oracle_log_identity=""
oracle_discovery_status="not-started"
oracle_log_found=0
oracle_log_preserved=0
completion_marker_found=0
schema_record_found=0
gamescope_log_found=0
ini_found=0
prefs_found=0
required_artifacts_valid=0
launcher_pid=""
launcher_status=125
launch_observed=0
cleanup_status=125
capture_complete=false
manifest_complete=false
run_failure_stage="preflight-abort"
if [[ ! -f "${project_root}/scripts/refr-transform-runner-finalization.sh" ||
    -L "${project_root}/scripts/refr-transform-runner-finalization.sh" ]]; then
    echo "Refusing to run: runner finalization helper is missing or symlinked." >&2
    exit 1
fi
source "${project_root}/scripts/refr-transform-runner-finalization.sh"
if [[ ! -f "${security_tool}" || -L "${security_tool}" ]]; then
    echo "Refusing to run: runner security helper is missing or symlinked." >&2
    exit 1
fi
expected_exe_hash="c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9"
expected_address_hash="c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"
if [[ -z "${timeout_bin}" || ! -x "${timeout_bin}" ]]; then
    echo "Refusing to run: bounded timeout utility is unavailable." >&2
    exit 1
fi

if [[ -L "${address_source}" ]]; then
    echo "Refusing to run: Address Library input must not be a symlink." >&2
    exit 1
fi
address_real="$(realpath -e -- "${address_source}" 2>/dev/null || true)"
if [[ -z "${address_real}" || "${address_real}" != "${runtime_private}/"* ]]; then
    echo "Refusing to run: Address Library must remain under runtime/private." >&2
    exit 1
fi
address_source="${address_real}"

for required in "${source_game}/SkyrimSE.exe" "${plugin_source}" \
    "${address_source}" "${gamescope_bin}" "${proton_bin}" \
    "${wineserver_bin}" "${launcher}"; do
    if [[ -z "${required}" || ! -f "${required}" || -L "${required}" ]]; then
        echo "Required immutable file is missing or symlinked: ${required}" >&2
        exit 1
    fi
done
exe_source="${source_game}/SkyrimSE.exe"
exe_identity="$(security snapshot-file "${exe_source}")"
security verify-file "${exe_source}" "${exe_identity}" "${expected_exe_hash}"
address_identity="$(security snapshot-private-file "${address_source}")"
security verify-private-file "${address_source}" "${address_identity}" "${expected_address_hash}"
plugin_hash="$(sha256sum "${plugin_source}" | cut -d' ' -f1)"
plugin_identity="$(security snapshot-file "${plugin_source}")"
security verify-file "${plugin_source}" "${plugin_identity}" "${plugin_hash}"
if pgrep -af 'SkyrimSE\.exe|skse64_loader\.exe' >/dev/null 2>&1; then
    echo "Refusing to run while an unrelated Skyrim process is present." >&2
    exit 1
fi

exe_hash="${expected_exe_hash}"
address_hash="${expected_address_hash}"
documents="${prefix_pfx}/drive_c/users/steamuser/Documents"
ini_directory="${documents}/My Games/Skyrim Special Edition"
oracle_log_directories=(
    "${documents}/My Games/Skyrim.INI/SKSE"
    "${documents}/My Games/Skyrim Special Edition/SKSE"
)
oracle_log_hint="${oracle_log_directories[0]}/GrassOracle.log"
mkdir -p "${prefix_root}" "${overlay_game}/Data/SKSE/Plugins" \
    "${capture_directory}/proton-logs" "${oracle_log_directories[@]}"
chmod 700 "${prefix_root}" "${overlay_game}" "${overlay_game}/Data" \
    "${overlay_game}/Data/SKSE" "${overlay_game}/Data/SKSE/Plugins" \
    "${capture_directory}/proton-logs" "${oracle_log_directories[@]}"
overlay_root_snapshot="$(security snapshot-dir "${overlay_game}")"
plugin_directory_snapshot="$(security snapshot-dir "${overlay_game}/Data/SKSE/Plugins")"
security verify-dir "${captures_root}" "${captures_root_snapshot}"
security verify-dir "${capture_directory}" "${capture_directory_snapshot}"
security verify-dir "${runtime_private}" "${runtime_private_snapshot}"
security verify-dir "${runtime_root}" "${runtime_root_snapshot}"
proton_env=(
    env STEAM_COMPAT_DATA_PATH="${prefix_root}" WINEPREFIX="${prefix_pfx}"
    STEAM_COMPAT_CLIENT_INSTALL_PATH="${steam_client}" STEAM_COMPAT_APP_ID=489830
    SteamAppId=489830 SteamGameId=489830 PROTON_LOG=1
    PROTON_LOG_DIR="${capture_directory}/proton-logs"
    GRASS_ORACLE_MODE=refr-transform
    GRASS_ORACLE_EXE_SHA256="${exe_hash}"
    GRASS_ORACLE_ADDRESS_LIBRARY_SHA256="${address_hash}"
)
if [[ ! -d "${prefix_pfx}" ]]; then
    "${proton_env[@]}" "${proton_bin}" run cmd.exe /c exit
fi

prefix_real="$(realpath -e -- "${prefix_pfx}")"
runtime_real="$(realpath -e -- "${runtime_root}")"
steam_prefix="$(realpath -m -- "/var/home/luke/.local/share/Steam/steamapps/compatdata/489830")"
if [[ "${prefix_real}" == "${steam_prefix}" || "${prefix_real}" == "${steam_prefix}/"* ||
    "${steam_prefix}" == "${prefix_real}/"* || "${prefix_real}" != "${runtime_real}/"* ]]; then
    echo "Refusing to run: dedicated prefix overlaps or escapes runtime/private." >&2
    exit 1
fi
if [[ -L "${documents}" || "$(realpath -m -- "${documents}")" != "${prefix_real}/"* ]]; then
    echo "Refusing to run: Documents path escapes dedicated prefix." >&2
    exit 1
fi
windows_overlay="Z:${overlay_game//\//\\}\\"
security verify-dir "${captures_root}" "${captures_root_snapshot}"
security verify-dir "${capture_directory}" "${capture_directory_snapshot}"
security verify-dir "${runtime_private}" "${runtime_private_snapshot}"
security verify-dir "${runtime_root}" "${runtime_root_snapshot}"
security verify-dir "${overlay_game}" "${overlay_root_snapshot}"
security verify-file "${exe_source}" "${exe_identity}" "${expected_exe_hash}"
security verify-private-file "${address_source}" "${address_identity}" "${expected_address_hash}"
security verify-file "${plugin_source}" "${plugin_identity}" "${plugin_hash}"
"${proton_env[@]}" "${proton_bin}" run reg.exe add \
    'HKLM\Software\Wow6432Node\Bethesda Softworks\Skyrim Special Edition' \
    /v 'installed path' /t REG_SZ /d "${windows_overlay}" /f >/dev/null

while IFS= read -r -d '' entry; do
    name="$(basename -- "${entry}")"
    case "${name}" in
        SkyrimSE.exe|Data|d3dx9_42.dll|d3dx9_42.log|flowchartx64.dll|Debug.log|imgui.ini|VFSIndexer.log|VFSIndexer-requests.tsv|vkd3d-proton.cache.write) continue ;;
    esac
    [[ -L "${entry}" ]] && continue
    [[ -e "${overlay_game}/${name}" || -L "${overlay_game}/${name}" ]] || ln -s "${entry}" "${overlay_game}/${name}"
done < <(find "${source_game}" -mindepth 1 -maxdepth 1 -print0)
while IFS= read -r -d '' entry; do
    name="$(basename -- "${entry}")"
    [[ "${name}" == SKSE ]] && continue
    [[ -L "${entry}" ]] && continue
    [[ -e "${overlay_game}/Data/${name}" || -L "${overlay_game}/Data/${name}" ]] || ln -s "${entry}" "${overlay_game}/Data/${name}"
done < <(find "${source_game}/Data" -mindepth 1 -maxdepth 1 -print0)
security verify-dir "${runtime_private}" "${runtime_private_snapshot}"
security verify-dir "${runtime_root}" "${runtime_root_snapshot}"
security verify-dir "${capture_directory}" "${capture_directory_snapshot}"
security verify-file "${exe_source}" "${exe_identity}" "${expected_exe_hash}"
security verify-private-file "${address_source}" "${address_identity}" "${expected_address_hash}"
security verify-file "${plugin_source}" "${plugin_identity}" "${plugin_hash}"
exe_overlay_identity="$(security secure-copy "${exe_source}" "${overlay_game}/SkyrimSE.exe" \
    "${overlay_game}" "${overlay_root_snapshot}" "${exe_identity}" "${expected_exe_hash}")"
plugin_overlay_identity="$(security secure-copy "${plugin_source}" "${overlay_game}/Data/SKSE/Plugins/GrassOracle.dll" \
    "${overlay_game}/Data/SKSE/Plugins" "${plugin_directory_snapshot}" \
    "${plugin_identity}" "${plugin_hash}")"
address_overlay_identity="$(security secure-copy-private "${address_source}" \
    "${overlay_game}/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin" \
    "${overlay_game}/Data/SKSE/Plugins" "${plugin_directory_snapshot}" \
    "${address_identity}" "${expected_address_hash}")"
security verify-file "${overlay_game}/SkyrimSE.exe" "${exe_overlay_identity}" "${expected_exe_hash}"
security verify-file "${overlay_game}/Data/SKSE/Plugins/GrassOracle.dll" \
    "${plugin_overlay_identity}" "${plugin_hash}"
security verify-private-file "${overlay_game}/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin" \
    "${address_overlay_identity}" "${expected_address_hash}"
mkdir -p "${ini_directory}"
chmod 700 "${ini_directory}"
ini_source="${project_root}/config/test/Skyrim.ini"
prefs_source="${project_root}/config/test/SkyrimPrefs.ini"
ini_hash="$(sha256sum "${ini_source}" | cut -d' ' -f1)"
prefs_hash="$(sha256sum "${prefs_source}" | cut -d' ' -f1)"
ini_identity="$(security snapshot-file "${ini_source}")"
prefs_identity="$(security snapshot-file "${prefs_source}")"
security verify-file "${ini_source}" "${ini_identity}" "${ini_hash}"
security verify-file "${prefs_source}" "${prefs_identity}" "${prefs_hash}"
security secure-copy "${ini_source}" "${ini_directory}/Skyrim.ini" \
    "${ini_directory}" "$(security snapshot-dir "${ini_directory}")" \
    "${ini_identity}" "${ini_hash}" >/dev/null
security secure-copy "${prefs_source}" "${ini_directory}/SkyrimPrefs.ini" \
    "${ini_directory}" "$(security snapshot-dir "${ini_directory}")" \
    "${prefs_identity}" "${prefs_hash}" >/dev/null
# Launch-boundary identity check: the copied executable, plugin, and private
# Address Library are held by device/inode snapshots and are never reopened
# through an unchecked post-hash path.
security verify-dir "${captures_root}" "${captures_root_snapshot}"
security verify-dir "${capture_directory}" "${capture_directory_snapshot}"
security verify-dir "${runtime_private}" "${runtime_private_snapshot}"
security verify-dir "${runtime_root}" "${runtime_root_snapshot}"
security verify-dir "${overlay_game}" "${overlay_root_snapshot}"
security verify-file "${overlay_game}/SkyrimSE.exe" "${exe_overlay_identity}" "${expected_exe_hash}"
security verify-file "${overlay_game}/Data/SKSE/Plugins/GrassOracle.dll" \
    "${plugin_overlay_identity}" "${plugin_hash}"
security verify-private-file "${overlay_game}/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin" \
    "${address_overlay_identity}" "${expected_address_hash}"

launcher_pid=""
launcher_status=125
launch_observed=0
process_cleanup_complete=1
runtime_cleanup_complete=0
gamescope_output_file="${runtime_root}/gamescope-output.log"
gamescope_log="${capture_directory}/gamescope.log"
oracle_log_max_bytes=16777216
oracle_log_path=""
oracle_log_identity=""
oracle_discovery_status="missing"
oracle_log_found=0
oracle_log_preserved=0
completion_marker_found=0
schema_record_found=0
gamescope_log_found=0
ini_found=0
prefs_found=0
required_artifacts_valid=0

discover_oracle_log()
{
    local discovery_output discovery_status
    discovery_output="$(security discover-oracle-log "${documents}" \
        --max-bytes "${oracle_log_max_bytes}" 2>/dev/null)"
    discovery_status=$?
    case "${discovery_status}" in
        0)
            if [[ -z "${discovery_output}" ||
                "${discovery_output}" != "${documents}/"* ||
                -L "${discovery_output}" ]]; then
                oracle_discovery_status="escape"
                return 1
            fi
            if oracle_log_identity="$(security snapshot-private-file "${discovery_output}" 2>/dev/null)"; then
                oracle_log_path="${discovery_output}"
                oracle_log_found=1
                oracle_discovery_status="found"
                return 0
            fi
            oracle_discovery_status="changed"
            return 1
            ;;
        3) oracle_discovery_status="missing" ;;
        4) oracle_discovery_status="multiple" ;;
        5) oracle_discovery_status="symlink" ;;
        6) oracle_discovery_status="hardlink" ;;
        7) oracle_discovery_status="oversize" ;;
        8) oracle_discovery_status="unsafe" ;;
        *) oracle_discovery_status="error" ;;
    esac
    oracle_log_path=""
    oracle_log_identity=""
    oracle_log_found=0
    return 1
}

poll_oracle_log()
{
    if ! discover_oracle_log; then
        return 1
    fi
    if ! security validate-oracle-log "${oracle_log_path}" \
        "${oracle_log_identity}" --max-bytes "${oracle_log_max_bytes}" >/dev/null 2>&1; then
        oracle_discovery_status="changed"
        oracle_log_found=0
        return 1
    fi
    if grep -q 'REFR transform capture complete' "${oracle_log_path}"; then
        completion_marker_found=1
        if grep -Eq '"schema"[[:space:]]*:[[:space:]]*2' "${oracle_log_path}"; then
            schema_record_found=1
        fi
        return 0
    fi
    return 1
}

if ! security secure-write "${gamescope_output_file}" "${runtime_root}" \
    "${runtime_root_snapshot}" </dev/null >/dev/null 2>&1 ||
    [[ -L "${gamescope_output_file}" ]]; then
    echo "Refusing to launch: gamescope output file cannot be created safely." >&2
    exit 1
fi
(
    cd "${overlay_game}"
    exec "${gamescope_bin}" --backend headless --output-width 854 --output-height 480 \
        --nested-width 854 --nested-height 480 --nested-refresh 30 -- \
        "${proton_env[@]}" bash "${launcher}" "${proton_bin}" "${overlay_game}" "${oracle_log_hint}" \
        >"${gamescope_output_file}" 2>&1
) &
launcher_pid="$!"
launch_observed=1
for _ in $(seq 1 120); do
    if poll_oracle_log; then
        break
    fi
    if ! kill -0 "${launcher_pid}" >/dev/null 2>&1; then
        break
    fi
    sleep 1
done
finalization_started=1
if finalize_capture; then
    finalization_status=0
else
    finalization_status=$?
fi
finalization_done=1
trap - EXIT INT TERM
if [[ "${finalization_status}" != 0 ]]; then
    echo "REFR transform capture incomplete (${run_failure_stage}); private diagnostics: ${capture_directory}" >&2
    exit 1
fi
echo "REFR transform capture completed: ${capture_directory}"
