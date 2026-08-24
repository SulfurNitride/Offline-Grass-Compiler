#!/usr/bin/env bash
set -euo pipefail
umask 077

if [[ "$#" != 2 ]]; then
    echo "usage: run-oracle-large-ref-merge-isolated.sh CAPTURE-DIRECTORY stock|a|b" >&2
    exit 2
fi
project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "${project_root}/scripts/observer-process-lifecycle.sh"
case "$2" in
    stock) case_id=stock-solitude; default_worldspace=00037EDF ;;
    a|b) case_id="fixture-order-${2}"; default_worldspace=02000800 ;;
    *) echo "unsupported order: $2" >&2; exit 2 ;;
esac
source_game="${project_root}/Skyrim Special Edition"
runtime_private="$(realpath -e -- "${project_root}/runtime/private" 2>/dev/null || true)"
captures_root="$(realpath -e -- "${project_root}/captures/private" 2>/dev/null || true)"
plugin_source="${GRASS_ORACLE_PLUGIN_SOURCE:-${project_root}/build/large-ref-tests/GrassOracle.dll}"
proton_root="${PROTON_ROOT:-/var/home/luke/.local/share/Steam/steamapps/common/Proton 10.0}"
proton_bin="${proton_root}/proton"
wineserver_bin="${proton_root}/files/bin/wineserver"
gamescope_bin="$(command -v gamescope || true)"
launcher="${project_root}/scripts/launch-headless-fixture.sh"
fixture_validator="${OGC_FIXTURE_VALIDATOR:-${project_root}/build/offline/offline_large_reference_fixture_parser_tests}"
address_source="${GRASS_ORACLE_ADDRESS_LIBRARY_SOURCE:-${runtime_private}/game-overlay/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin}"
config_ini="${project_root}/config/test/Skyrim.ini"
config_prefs="${project_root}/config/test/SkyrimPrefs.ini"
case "$1" in /*) capture_candidate="$1" ;; *) capture_candidate="${PWD}/$1" ;; esac
capture_parent="$(realpath -e -- "$(dirname -- "${capture_candidate}")" 2>/dev/null || true)"
capture_leaf="$(basename -- "${capture_candidate}")"
if [[ -z "${captures_root}" || "${capture_parent}" != "${captures_root}" ||
    -z "${capture_leaf}" || "${capture_leaf}" == "." || "${capture_leaf}" == ".." ||
    "${capture_leaf}" == */* || -e "${capture_candidate}" || -L "${capture_candidate}" ]]; then
    echo "capture directory must be a new direct child of captures/private" >&2
    exit 1
fi
if [[ ! -d "${runtime_private}" || -L "${runtime_private}" ]]; then
    echo "runtime/private must be a real directory" >&2
    exit 1
fi
for required in "${source_game}/SkyrimSE.exe" "${source_game}/skse64_loader.exe" \
    "${plugin_source}" "${address_source}" "${proton_bin}" "${wineserver_bin}" \
    "${gamescope_bin}" "${launcher}" "${fixture_validator}" "${config_ini}" "${config_prefs}"; do
    if [[ -z "${required}" || ! -f "${required}" || -L "${required}" ]]; then
        echo "required immutable input is missing or symlinked: ${required}" >&2
        exit 1
    fi
done
address_source="$(realpath -e -- "${address_source}" 2>/dev/null || true)"
if [[ -z "${address_source}" || "${address_source}" != "${runtime_private}/"* ]]; then
    echo "Address Library must remain a real file under runtime/private" >&2
    exit 1
fi
mkdir -m 700 -- "${capture_candidate}"
capture_directory="$(realpath -e -- "${capture_candidate}")"
runtime_id="large-ref-merge-$(date -u +%Y%m%dT%H%M%SZ)-$$"
runtime_root="${runtime_private}/${runtime_id}"
prefix_root="${runtime_root}/compatdata"
prefix_pfx="${prefix_root}/pfx"
overlay_game="${runtime_root}/game-overlay"
fixture_directory="${runtime_root}/fixture"
if [[ -e "${runtime_root}" || -L "${runtime_root}" ]]; then
    echo "fresh runtime root already exists" >&2
    exit 1
fi
# Set before installing traps; only set to 1 after exact prefix creation.
OBSERVER_PREFIX_INITIALIZED=0
OBSERVER_RUNNER_CLEANUP_DONE=0
OBSERVER_RUNNER_CLEANUP_STATUS=1
launcher_pid=""
launcher_starttime=""
runner_final_success=0
mkdir -m 700 -- "${runtime_root}" "${prefix_root}" "${overlay_game}" \
    "${capture_directory}/proton-logs"
cleanup()
{
    local original_status="$?" abnormal=1 cleanup_status=1 remove_status=1
    [[ "${original_status}" == 0 && "${runner_final_success}" == 1 ]] && abnormal=0
    set +e
    observer_runner_cleanup "${abnormal}"; cleanup_status=$?
    if [[ "${original_status}" == 0 && "${runner_final_success}" == 1 && "${cleanup_status}" == 0 ]]; then
        observer_remove_runtime_root_after_cleanup; remove_status=$?
    fi
    trap - EXIT
    if [[ "${original_status}" != 0 ]]; then
        echo "large-ref-merge failed; preserving ${capture_directory}" >&2
        exit "${original_status}"
    fi
    if [[ "${cleanup_status}" != 0 || "${remove_status}" != 0 ]]; then
        echo "large-ref-merge cleanup failed; preserving ${runtime_root}" >&2
        exit 1
    fi
    exit 0
}
trap cleanup EXIT
trap 'exit 143' INT TERM

exe_hash="$(sha256sum "${source_game}/SkyrimSE.exe" | cut -d' ' -f1)"
address_hash="$(sha256sum "${address_source}" | cut -d' ' -f1)"
oracle_dll_hash="$(sha256sum "${plugin_source}" | cut -d' ' -f1)"
verify_immutable_inputs()
{
    [[ "$(sha256sum "${source_game}/SkyrimSE.exe" | cut -d' ' -f1)" == "${exe_hash}" ]] || return 1
    [[ "$(sha256sum "${address_source}" | cut -d' ' -f1)" == "${address_hash}" ]] || return 1
    [[ "$(sha256sum "${plugin_source}" | cut -d' ' -f1)" == "${oracle_dll_hash}" ]] || return 1
}
verify_immutable_inputs || { echo "immutable source identity changed" >&2; exit 1; }

# Match the validated REFR runner's stock overlay: archives and immutable game
# inputs stay linked to the ignored test install; only fixture inputs/plugin
# copies are materialized below runtime/private.
while IFS= read -r -d '' entry; do
    name="$(basename -- "${entry}")"; [[ "${name}" == Data ]] && continue
    ln -s -- "${entry}" "${overlay_game}/${name}"
done < <(find "${source_game}" -mindepth 1 -maxdepth 1 -print0)
mkdir -m 700 -- "${overlay_game}/Data"
while IFS= read -r -d '' entry; do
    name="$(basename -- "${entry}")"
    ln -s -- "${entry}" "${overlay_game}/Data/${name}"
done < <(find "${source_game}/Data" -mindepth 1 -maxdepth 1 -print0)
mkdir -m 700 -- "${overlay_game}/Data/SKSE" "${overlay_game}/Data/SKSE/Plugins"
cp --reflink=auto -- "${plugin_source}" "${overlay_game}/Data/SKSE/Plugins/GrassOracle.dll"
cp --reflink=auto -- "${address_source}" "${overlay_game}/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin"

plugin_identity_path="${source_game}/Data/Skyrim.esm"
worldspace="${default_worldspace}"
if [[ "${2}" != stock ]]; then
    python3 "${project_root}/tools/generate_large_ref_fixture.py" --output-dir "${fixture_directory}" --order "$2"
    "${fixture_validator}" "${fixture_directory}" "$2"
    for plugin in MergeMaster.esm MergeSiblingA.esp MergeSiblingB.esp; do
        cp --reflink=auto -- "${fixture_directory}/${plugin}" "${overlay_game}/Data/${plugin}"
    done
    worldspace="$(python3 - "${fixture_directory}/FixtureManifest.json" <<'PY'
import json, sys
value = json.load(open(sys.argv[1], encoding="ascii"))
allowed = ["Skyrim.esm", "Update.esm", "MergeMaster.esm", "MergeSiblingA.esp", "MergeSiblingB.esp"]
reverse = ["Skyrim.esm", "Update.esm", "MergeMaster.esm", "MergeSiblingB.esp", "MergeSiblingA.esp"]
if value.get("runtime_load_order") not in (allowed, reverse):
    raise SystemExit("fixture runtime load order is not allowlisted")
worldspace = value.get("runtime_worldspace_form_id")
if worldspace != "02000800":
    raise SystemExit("fixture runtime WRLD FormID was not derived from load order")
print(worldspace)
PY
)"
    plugin_identity_path="${fixture_directory}/FixtureManifest.json"
fi
# Runtime field plugin_sha256 is the runner-attested Skyrim.esm/fixture
# manifest identity; the DLL identity is separately checked above.
plugin_hash="$(sha256sum "${plugin_identity_path}" | cut -d' ' -f1)"

env STEAM_COMPAT_DATA_PATH="${prefix_root}" WINEPREFIX="${prefix_pfx}" \
    STEAM_COMPAT_CLIENT_INSTALL_PATH="${proton_root}" STEAM_COMPAT_APP_ID=489830 \
    SteamAppId=489830 SteamGameId=489830 "${proton_bin}" run cmd.exe /c exit >/dev/null 2>&1
if [[ ! -d "${prefix_pfx}" || -L "${prefix_pfx}" ]]; then
    echo "Proton did not create the dedicated prefix" >&2; exit 1
fi
OBSERVER_PREFIX_INITIALIZED=1
documents="${prefix_pfx}/drive_c/users/steamuser/Documents"
ini_directory="${documents}/My Games/Skyrim Special Edition"
mkdir -m 700 -p -- "${ini_directory}" "${ini_directory}/SKSE" "${documents}/My Games/Skyrim.INI/SKSE"
cp -- "${config_ini}" "${ini_directory}/Skyrim.ini"
cp -- "${config_prefs}" "${ini_directory}/SkyrimPrefs.ini"
plugins_file="${prefix_pfx}/drive_c/users/steamuser/AppData/Local/Skyrim Special Edition/Plugins.txt"
mkdir -m 700 -p -- "$(dirname -- "${plugins_file}")"
{
    printf '*Skyrim.esm\n*Update.esm\n'
    if [[ "${2}" != stock ]]; then
        printf '*MergeMaster.esm\n'
        if [[ "${2}" == a ]]; then printf '*MergeSiblingA.esp\n*MergeSiblingB.esp\n';
        else printf '*MergeSiblingB.esp\n*MergeSiblingA.esp\n'; fi
    fi
} >"${plugins_file}"

if [[ "$(sha256sum "${overlay_game}/SkyrimSE.exe" | cut -d' ' -f1)" != "${exe_hash}" ||
    "$(sha256sum "${overlay_game}/Data/SKSE/Plugins/GrassOracle.dll" | cut -d' ' -f1)" != "${oracle_dll_hash}" ||
    "$(sha256sum "${overlay_game}/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin" | cut -d' ' -f1)" != "${address_hash}" ]]; then
    echo "overlay identity changed before launch" >&2; exit 1
fi
oracle_log_hint="${documents}/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
proton_env=(
    env STEAM_COMPAT_DATA_PATH="${prefix_root}" WINEPREFIX="${prefix_pfx}"
    STEAM_COMPAT_CLIENT_INSTALL_PATH="${proton_root}" STEAM_COMPAT_APP_ID=489830
    SteamAppId=489830 SteamGameId=489830 GRASS_ORACLE_MODE=large-ref-merge
    GRASS_ORACLE_LARGE_REF_CASE="${case_id}" GRASS_ORACLE_LARGE_REF_WORLDSPACE="${worldspace}"
    GRASS_ORACLE_EXE_SHA256="${exe_hash}" GRASS_ORACLE_ADDRESS_LIBRARY_SHA256="${address_hash}"
    GRASS_ORACLE_PLUGIN_SHA256="${plugin_hash}"
)
gamescope_output="${runtime_root}/gamescope.log"
(
    cd "${overlay_game}"
    "${proton_env[@]}" "${gamescope_bin}" --backend headless --output-width 854 --output-height 480 \
        --nested-width 854 --nested-height 480 --nested-refresh 30 -- \
        "${proton_env[@]}" bash "${launcher}" "${proton_bin}" "${overlay_game}" "${oracle_log_hint}"
) >"${gamescope_output}" 2>&1 &
launcher_pid="$!"
launcher_starttime="$(observer_process_starttime "${launcher_pid}" || true)"
[[ "${launcher_starttime}" =~ ^[0-9]+$ ]] || { echo "launcher identity unavailable" >&2; exit 1; }
if ! observer_wait_process_exit_bounded "${launcher_pid}" "${OBSERVER_LAUNCH_GRACE_TICKS:-1200}" ||
    [[ "${OBSERVER_WAIT_STATUS:-125}" != 0 ]]; then
    echo "headless fixture launcher exceeded bound or failed" >&2; exit 1
fi
launcher_pid=""
verify_immutable_inputs || { echo "immutable source identity changed during run" >&2; exit 1; }

python3 - "${prefix_pfx}" "${capture_directory}/capture.jsonl" <<'PY'
import json, pathlib, sys
prefix, destination = map(pathlib.Path, sys.argv[1:])
records = []
for path in prefix.rglob("GrassOracle.log"):
    if path.is_symlink() or not path.is_file() or path.stat().st_size > 16 * 1024 * 1024:
        continue
    for line in path.read_text(encoding="utf-8", errors="strict").splitlines():
        try: value = json.loads(line)
        except json.JSONDecodeError: continue
        if isinstance(value, dict) and value.get("event") == "large-ref-merge-capture": records.append(value)
if len(records) != 1 or records[0].get("status") != "ready":
    raise SystemExit("expected exactly one ready large-ref-merge event")
destination.write_text(json.dumps(records[0], separators=(",", ":")) + chr(10), encoding="utf-8")
PY
python3 "${project_root}/tools/summarize_large_ref_runtime_capture.py" validate "${capture_directory}/capture.jsonl" \
    --expected-exe-sha256 "${exe_hash}" --expected-address-library-sha256 "${address_hash}" \
    --expected-plugin-sha256 "${plugin_hash}" --expected-worldspace "${worldspace}" >"${capture_directory}/Summary.json"
runner_final_success=1
