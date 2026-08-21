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

remove_runtime_root()
{
    if [[ ! -d "${runtime_root}" || -L "${runtime_root}" ]]; then
        return 0
    fi
    local resolved
    resolved="$(realpath -e -- "${runtime_root}" 2>/dev/null || true)"
    if [[ "${resolved}" == "${runtime_private}/"* &&
        "$(dirname -- "${resolved}")" == "${runtime_private}" ]]; then
        security remove-child "${runtime_private}" "${resolved}" \
            "${runtime_private_snapshot}" "${runtime_root_snapshot}" >/dev/null 2>&1 || true
    fi
}

cleanup_all()
{
    if declare -F cleanup >/dev/null 2>&1; then
        cleanup
    fi
    remove_runtime_root
}
trap cleanup_all EXIT INT TERM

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
if [[ ! -f "${security_tool}" || -L "${security_tool}" ]]; then
    echo "Refusing to run: runner security helper is missing or symlinked." >&2
    exit 1
fi
expected_exe_hash="c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9"
expected_address_hash="c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"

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
oracle_log_directory="${documents}/My Games/Skyrim.INI/SKSE"
log_file="${oracle_log_directory}/GrassOracle.log"
mkdir -p "${prefix_root}" "${overlay_game}/Data/SKSE/Plugins" \
    "${capture_directory}/proton-logs"
chmod 700 "${prefix_root}" "${overlay_game}" "${overlay_game}/Data" \
    "${overlay_game}/Data/SKSE" "${overlay_game}/Data/SKSE/Plugins" \
    "${capture_directory}/proton-logs"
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
mkdir -p "${ini_directory}" "${oracle_log_directory}"
chmod 700 "${ini_directory}" "${oracle_log_directory}"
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
if [[ -L "${log_file}" ]]; then
    echo "Refusing to run: Oracle log path is a symlink." >&2
    exit 1
fi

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
cleanup()
{
    WINEPREFIX="${prefix_pfx}" "${wineserver_bin}" -k >/dev/null 2>&1 || true
    if [[ -n "${launcher_pid}" ]]; then
        kill "${launcher_pid}" >/dev/null 2>&1 || true
        for _ in $(seq 1 10); do
            kill -0 "${launcher_pid}" >/dev/null 2>&1 || break
            sleep 0.1
        done
        kill -KILL "${launcher_pid}" >/dev/null 2>&1 || true
        wait "${launcher_pid}" >/dev/null 2>&1 || true
    fi
}
gamescope_log="${capture_directory}/gamescope.log"
(
    cd "${overlay_game}"
    set +e
    gamescope_output="$("${gamescope_bin}" --backend headless --output-width 854 --output-height 480 \
        --nested-width 854 --nested-height 480 --nested-refresh 30 -- \
        "${proton_env[@]}" bash "${launcher}" "${proton_bin}" "${overlay_game}" "${log_file}" 2>&1)"
    gamescope_status=$?
    printf '%s' "${gamescope_output}" | security secure-write "${gamescope_log}" \
        "${capture_directory}" "${capture_directory_snapshot}" >/dev/null
    exit "${gamescope_status}"
) &
launcher_pid="$!"
complete=0
for _ in $(seq 1 120); do
    if [[ -f "${log_file}" && ! -L "${log_file}" ]] &&
        grep -q 'REFR transform capture complete' "${log_file}"; then
        complete=1
        break
    fi
    kill -0 "${launcher_pid}" >/dev/null 2>&1 || break
    sleep 1
done
cleanup
gamescope_log_snapshot="$(security snapshot-file "${gamescope_log}")"
security verify-dir "${captures_root}" "${captures_root_snapshot}"
security verify-dir "${capture_directory}" "${capture_directory_snapshot}"
security verify-dir "${runtime_private}" "${runtime_private_snapshot}"
security verify-dir "${runtime_root}" "${runtime_root_snapshot}"
security verify-file "${gamescope_log}" "${gamescope_log_snapshot}" "$(sha256sum "${gamescope_log}" | cut -d' ' -f1)"
if [[ -f "${log_file}" && ! -L "${log_file}" ]]; then
    oracle_log_hash="$(sha256sum "${log_file}" | cut -d' ' -f1)"
    oracle_log_identity="$(security snapshot-file "${log_file}")"
    security secure-copy "${log_file}" "${capture_directory}/GrassOracle.log" \
        "${capture_directory}" "${capture_directory_snapshot}" \
        "${oracle_log_identity}" "${oracle_log_hash}" >/dev/null
fi
ini_capture_hash="$(sha256sum "${ini_directory}/Skyrim.ini" | cut -d' ' -f1)"
ini_capture_identity="$(security snapshot-file "${ini_directory}/Skyrim.ini")"
prefs_capture_hash="$(sha256sum "${ini_directory}/SkyrimPrefs.ini" | cut -d' ' -f1)"
prefs_capture_identity="$(security snapshot-file "${ini_directory}/SkyrimPrefs.ini")"
security secure-copy "${ini_directory}/Skyrim.ini" "${capture_directory}/Skyrim.ini" \
    "${capture_directory}" "${capture_directory_snapshot}" \
    "${ini_capture_identity}" "${ini_capture_hash}" >/dev/null
security secure-copy "${ini_directory}/SkyrimPrefs.ini" "${capture_directory}/SkyrimPrefs.ini" \
    "${capture_directory}" "${capture_directory_snapshot}" \
    "${prefs_capture_identity}" "${prefs_capture_hash}" >/dev/null
metadata="$(printf '{"runtime":"1.6.1170.0","executable_sha256":"%s","address_library_sha256":"%s","capture_complete":%s}\n' \
    "${exe_hash}" "${address_hash}" "${complete}")"
printf '%s' "${metadata}" | security secure-write "${capture_directory}/RunnerMetadata.json" \
    "${capture_directory}" "${capture_directory_snapshot}" >/dev/null
if [[ "${complete}" != 1 ]]; then
    echo "REFR transform capture did not complete; private diagnostics: ${capture_directory}" >&2
    exit 1
fi
security verify-dir "${capture_directory}" "${capture_directory_snapshot}"
hash_inputs=(
    "${capture_directory}/gamescope.log"
    "${capture_directory}/RunnerMetadata.json"
    "${capture_directory}/Skyrim.ini"
    "${capture_directory}/SkyrimPrefs.ini"
)
if [[ -f "${capture_directory}/GrassOracle.log" &&
    ! -L "${capture_directory}/GrassOracle.log" ]]; then
    hash_inputs+=("${capture_directory}/GrassOracle.log")
fi
hashes="$(sha256sum "${hash_inputs[@]}")"
printf '%s\n' "${hashes}" | security secure-write "${capture_directory}/SHA256SUMS" \
    "${capture_directory}" "${capture_directory_snapshot}" >/dev/null
remove_runtime_root
if [[ -e "${runtime_root}" || -L "${runtime_root}" ]]; then
    echo "Refusing to report success: isolated runtime cleanup failed." >&2
    exit 1
fi
trap - EXIT INT TERM
echo "REFR transform capture completed: ${capture_directory}"
