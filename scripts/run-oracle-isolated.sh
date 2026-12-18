#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source_game="${project_root}/Skyrim Special Edition"
runtime_root="${project_root}/runtime/private"
prefix_root="${runtime_root}/compatdata-proton10"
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
expected_profile_attestor_sha256="d165c78f805617fdac3d7843522917c918112415fde8bfeefbf59a6a5f1f0dcd"
steam_client="/var/home/luke/.local/share/Steam"
plugin_source="${project_root}/build/GrassOracle.dll"
address_library_default="${runtime_root}/game-overlay/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin"
address_library_source="${GRASS_ORACLE_ADDRESS_LIBRARY_SOURCE:-${address_library_default}}"
documents="${prefix_pfx}/drive_c/users/steamuser/Documents"
ini_directory="${documents}/My Games/Skyrim Special Edition"
oracle_log_directory="${documents}/My Games/Skyrim.INI/SKSE"
log_file="${oracle_log_directory}/GrassOracle.log"
proton_log_directory="${project_root}/captures/private/proton-logs"
gamescope_bin="$(command -v gamescope || true)"
headless_fixture_launcher="${project_root}/scripts/launch-headless-fixture.sh"
capture_summarizer="${project_root}/tools/summarize_capture.py"

expected_exe_hash="c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9"
expected_address_library_hash="c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"
actual_exe_hash="$(sha256sum "${source_game}/SkyrimSE.exe" | cut -d' ' -f1)"
if [[ "${actual_exe_hash}" != "${expected_exe_hash}" ]]; then
    echo "Refusing to run: SkyrimSE.exe does not match the audited 1.6.1170 executable." >&2
    exit 1
fi

runtime_realpath="$(realpath -e "${runtime_root}")"
if [[ ! -f "${address_library_source}" || -L "${address_library_source}" ]]; then
    echo "Refusing to run: Address Library source must be a regular private file." >&2
    exit 1
fi
address_library_realpath="$(realpath -e "${address_library_source}")"
case "${address_library_realpath}" in
    "${runtime_realpath}"/*)
        address_library_source="${address_library_realpath}"
        ;;
    *)
        echo "Refusing to run: Address Library source must remain under runtime/private." >&2
        exit 1
        ;;
esac

for required in \
    "${gamescope_bin}" \
    "${headless_fixture_launcher}" \
    "${capture_summarizer}" \
    "${proton_bin}" \
    "${wineserver_bin}" \
    "${wine64_bin}" \
    "${ntdll_unix_bin}" \
    "${ntdll_windows_bin}" \
    "${profile_attestor}" \
    "${plugin_source}" \
    "${address_library_source}"; do
    if [[ ! -e "${required}" ]]; then
        echo "Required file is missing: ${required}" >&2
        exit 1
    fi
done

actual_address_library_hash="$(sha256sum "${address_library_source}" | cut -d' ' -f1)"
if [[ "${actual_address_library_hash}" != "${expected_address_library_hash}" ]]; then
    echo "Refusing to run: private Address Library does not match the audited database." >&2
    exit 1
fi
mkdir -p \
    "${prefix_root}" \
    "${overlay_game}" \
    "${overlay_game}/Data" \
    "${overlay_game}/Data/SKSE/Plugins" \
    "${proton_log_directory}"

proton_env=(
    env
    STEAM_COMPAT_DATA_PATH="${prefix_root}"
    STEAM_COMPAT_CLIENT_INSTALL_PATH="${steam_client}"
    STEAM_COMPAT_APP_ID=489830
    SteamAppId=489830
    SteamGameId=489830
    PROTON_LOG=1
    PROTON_LOG_DIR="${proton_log_directory}"
    OGC_SELECTED_PROTON_SCRIPT="${proton_bin}"
    OGC_SELECTED_PROTON_WINESERVER="${wineserver_bin}"
    OGC_SELECTED_PROTON_WINE64="${wine64_bin}"
    OGC_SELECTED_PROTON_NTDLL_UNIX="${ntdll_unix_bin}"
    OGC_SELECTED_PROTON_NTDLL_WINDOWS="${ntdll_windows_bin}"
    OGC_SELECTED_PROTON_PROFILE_ID="${selected_proton_profile_id}"
    OGC_SELECTED_PROTON_PROFILE_SHA256="${selected_proton_profile_sha256}"
)

if [[ ! -d "${prefix_pfx}" ]]; then
    "${proton_env[@]}" "${proton_bin}" run cmd.exe /c exit
fi

windows_overlay="Z:${overlay_game//\//\\}\\"
"${proton_env[@]}" "${proton_bin}" run reg.exe add \
    'HKLM\Software\Wow6432Node\Bethesda Softworks\Skyrim Special Edition' \
    /v 'installed path' \
    /t REG_SZ \
    /d "${windows_overlay}" \
    /f >/dev/null

steam_prefix="/var/home/luke/.local/share/Steam/steamapps/compatdata/489830"
if [[ "$(realpath "${prefix_root}")" == "$(realpath "${steam_prefix}")" ]]; then
    echo "Refusing to run in Steam's Skyrim prefix." >&2
    exit 1
fi
if [[ -L "${documents}" || "$(realpath "${documents}")" != "${prefix_pfx}"/* ]]; then
    echo "Refusing to run: the dedicated Documents directory escapes its prefix." >&2
    exit 1
fi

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

cmake -E remove -f \
    "${overlay_game}/Data/SKSE/Plugins/NGIO-NG.dll" \
    "${overlay_game}/Data/SKSE/Plugins/GrassControl.ini" \
    "${overlay_game}/PrecacheGrass.txt"

cmake -E remove_directory "${overlay_game}/Data/Grass"
mkdir -p "${overlay_game}/Data/Grass"

mkdir -p "${ini_directory}" "${ini_directory}/SKSE" "${oracle_log_directory}"
cmake -E copy_if_different \
    "${project_root}/config/test/Skyrim.ini" \
    "${ini_directory}/Skyrim.ini"
cmake -E copy_if_different \
    "${project_root}/config/test/SkyrimPrefs.ini" \
    "${ini_directory}/SkyrimPrefs.ini"

run_id="$(date -u +%Y%m%dT%H%M%SZ)"
capture_directory="${project_root}/captures/private/${run_id}"
mkdir -p "${capture_directory}"
if [[ -f "${log_file}" ]]; then
    cmake -E copy "${log_file}" "${capture_directory}/GrassOracle.previous.log"
fi
cmake -E remove -f "${log_file}"

launcher_pid=""
cleanup()
{
    WINEPREFIX="${prefix_pfx}" "${wineserver_bin}" -k >/dev/null 2>&1 || true
    if [[ -n "${launcher_pid}" ]]; then
        kill "${launcher_pid}" >/dev/null 2>&1 || true
        for _ in $(seq 1 10); do
            if ! kill -0 "${launcher_pid}" 2>/dev/null; then
                break
            fi
            sleep 0.1
        done
        if kill -0 "${launcher_pid}" 2>/dev/null; then
            kill -KILL "${launcher_pid}" >/dev/null 2>&1 || true
        fi
        wait "${launcher_pid}" >/dev/null 2>&1 || true
    fi
}
trap cleanup EXIT INT TERM

(
    cd "${overlay_game}"
    "${gamescope_bin}" \
        --backend headless \
        --output-width 854 \
        --output-height 480 \
        --nested-width 854 \
        --nested-height 480 \
        --nested-refresh 30 \
        -- \
        "${proton_env[@]}" \
        bash "${headless_fixture_launcher}" \
        "${profile_attestor}" "${expected_profile_attestor_sha256}" \
        "${overlay_game}" "${log_file}"
) >"${capture_directory}/gamescope.log" 2>&1 &
launcher_pid="$!"

capture_complete=0
for _ in $(seq 1 90); do
    if [[ -f "${log_file}" ]] &&
       grep -q "Stage-1 capture complete" "${log_file}"; then
        capture_complete=1
        break
    fi
    if ! kill -0 "${launcher_pid}" 2>/dev/null; then
        break
    fi
    sleep 1
done

cleanup
trap - EXIT INT TERM

if [[ -f "${log_file}" ]]; then
    cmake -E copy "${log_file}" "${capture_directory}/GrassOracle.log"
fi
cmake -E copy_if_different \
    "${ini_directory}/Skyrim.ini" \
    "${capture_directory}/Skyrim.ini"
cmake -E copy_if_different \
    "${ini_directory}/SkyrimPrefs.ini" \
    "${capture_directory}/SkyrimPrefs.ini"

if [[ "${capture_complete}" != 1 ]]; then
    echo "GrassOracle did not report a complete capture." >&2
    echo "Private diagnostics: ${capture_directory}" >&2
    exit 1
fi

"${capture_summarizer}" \
    "${capture_directory}/GrassOracle.log" \
    > "${capture_directory}/CaptureSummary.json"

sha256sum \
    "${capture_directory}/GrassOracle.log" \
    "${capture_directory}/CaptureSummary.json" \
    "${capture_directory}/Skyrim.ini" \
    "${capture_directory}/SkyrimPrefs.ini" \
    > "${capture_directory}/SHA256SUMS"

echo "GrassOracle capture completed: ${capture_directory}"
