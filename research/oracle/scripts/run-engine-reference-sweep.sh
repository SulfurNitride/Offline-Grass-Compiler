#!/usr/bin/env bash
# Engine reference sweep: let Skyrim 1.6.1170 itself generate and save grass
# caches for every exterior cell of a controlled load order.
#
# The engine places grass and its native writer saves each cache. NGIO-NG
# 1.6.x (from before its 2026-10-15 rewrite, which replaced the engine's patch
# placement) only drives the cell schedule and repairs the writer's path; its
# collision and cliff features are disabled. See
# docs/experiments/engine-reference-sweep.md.
#
# Inputs (all private, never committed):
#   OGC_SWEEP_NGIO_DLL       NGIO-NG 1.6.x DLL (required)
#   OGC_SWEEP_ADDRESS_LIB    versionlib-1-6-1170-0.bin (audited hash enforced)
#   OGC_SWEEP_PROTON         Proton directory (default: GE-Proton10-34)
#   OGC_SWEEP_PLUGINS        space-separated master list (default: five masters)
#   OGC_SWEEP_MAX_LAUNCHES   restart budget (default 60)
#   OGC_SWEEP_DATA_VIEW      directory from research/oracle/scripts/build-mo2-data-overlay.py:
#                            its Data replaces the master-only Data, and its
#                            plugins.txt becomes the game's plugin list
#   OGC_SWEEP_CCC            Skyrim.ccc to use (default: an empty one)
#   OGC_SWEEP_EXTRA_INI      INI text appended to the generated Skyrim.ini,
#                            e.g. a modlist's [Grass] section
#   OGC_SWEEP_RAYCAST_CONFIG file whose lines replace the [RayCastConfig]
#                            section of the generated GrassControl.ini
#                            (default: ray cast and grass cliffs off)
#   OGC_SWEEP_EXTEND_GRASS_COUNT  NGIO Extend-grass-count, true or false
#                            (default false, the stock engine's types)
#   OGC_SWEEP_EXTRA_SKSE     colon-separated SKSE/Plugins folders whose files
#                            are copied next to NGIO (e.g. Engine Fixes and
#                            Crash Logger, to keep a large modlist stable)
set -euo pipefail

die() { echo "engine-reference-sweep: $*" >&2; exit 1; }

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
source_game="${project_root}/Skyrim Special Edition"
runtime_root="${project_root}/runtime/private"
overlay="${runtime_root}/sweep-game"
prefix_root="${runtime_root}/compatdata-sweep"
steam_root="${HOME}/.local/share/Steam"
proton_dir="${OGC_SWEEP_PROTON:-${steam_root}/compatibilitytools.d/GE-Proton10-34}"
ngio_dll="${OGC_SWEEP_NGIO_DLL:?set OGC_SWEEP_NGIO_DLL to an NGIO-NG 1.6.x DLL}"
address_lib="${OGC_SWEEP_ADDRESS_LIB:-${HOME}/.local/share/fluorine/Frostbound/mods/Address Library/SKSE/Plugins/versionlib-1-6-1170-0.bin}"
plugins="${OGC_SWEEP_PLUGINS:-Skyrim.esm Update.esm Dawnguard.esm HearthFires.esm Dragonborn.esm}"
max_launches="${OGC_SWEEP_MAX_LAUNCHES:-60}"
data_view="${OGC_SWEEP_DATA_VIEW:-}"
ccc_source="${OGC_SWEEP_CCC:-}"
extra_ini="${OGC_SWEEP_EXTRA_INI:-}"
extend_grass_count="${OGC_SWEEP_EXTEND_GRASS_COUNT:-false}"
[[ "${extend_grass_count}" == true || "${extend_grass_count}" == false ]] ||
    { echo "OGC_SWEEP_EXTEND_GRASS_COUNT must be true or false" >&2; exit 2; }
if [[ -n "${data_view}" ]]; then
    [[ -d "${data_view}/Data" && -f "${data_view}/plugins.txt" ]] || die "invalid data view: ${data_view}"
    plugins="$(tr -d '\r' < "${data_view}/load-order.txt" | tr '\n' ' ')"
fi

expected_exe_sha256="c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9"
expected_address_lib_sha256="c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"

[[ "$(sha256sum "${source_game}/SkyrimSE.exe" | cut -d' ' -f1)" == "${expected_exe_sha256}" ]] ||
    die "SkyrimSE.exe is not the audited 1.6.1170 executable"
[[ "$(sha256sum "${address_lib}" | cut -d' ' -f1)" == "${expected_address_lib_sha256}" ]] ||
    die "Address Library does not match the audited database"
[[ -f "${ngio_dll}" ]] || die "missing NGIO DLL: ${ngio_dll}"
[[ -x "${proton_dir}/proton" ]] || die "missing Proton: ${proton_dir}"
steam_prefix="$(realpath -m "${steam_root}/steamapps/compatdata/489830")"
[[ "$(realpath -m "${prefix_root}")" != "${steam_prefix}" ]] || die "refusing Steam's own Skyrim prefix"

resume=0
if [[ "${1:-}" == "--resume" ]]; then
    resume=1
fi

mkdir -p "${runtime_root}"
if [[ "${resume}" == 0 ]]; then
    rm -rf "${overlay}"
fi
mkdir -p "${overlay}/Data/SKSE/Plugins" "${overlay}/Data/Grass"

# Game root: link everything except Data and files the run must control.
while IFS= read -r -d '' entry; do
    name="$(basename "${entry}")"
    case "${name}" in
        Data|Skyrim.ccc|PrecacheGrass.txt|Debug.log|d3dx9_42.log|imgui.ini) continue ;;
    esac
    [[ -e "${overlay}/${name}" || -L "${overlay}/${name}" ]] || ln -s "${entry}" "${overlay}/${name}"
done < <(find "${source_game}" -mindepth 1 -maxdepth 1 -print0)
# An empty Skyrim.ccc keeps Creation Club content out of the load order.
if [[ -n "${ccc_source}" ]]; then
    cp -f "${ccc_source}" "${overlay}/Skyrim.ccc"
else
    : > "${overlay}/Skyrim.ccc"
fi

if [[ -n "${data_view}" ]]; then
    # Data: every top-level entry of the MO2 view except SKSE and Grass,
    # which this run controls.
    while IFS= read -r -d '' entry; do
        name="$(basename "${entry}")"
        case "${name,,}" in skse|grass) continue ;; esac
        [[ -e "${overlay}/Data/${name}" || -L "${overlay}/Data/${name}" ]] || ln -s "${entry}" "${overlay}/Data/${name}"
    done < <(find "${data_view}/Data" -mindepth 1 -maxdepth 1 -print0)
fi
# Data: only the selected masters and their archives, plus the vanilla archives.
[[ -n "${data_view}" ]] || for plugin in ${plugins}; do
    [[ -f "${source_game}/Data/${plugin}" ]] || die "missing master ${plugin}"
    ln -sf "${source_game}/Data/${plugin}" "${overlay}/Data/${plugin}"
    stem="${plugin%.*}"
    for archive in "${source_game}/Data/${stem}"*.bsa; do
        [[ -e "${archive}" ]] && ln -sf "${archive}" "${overlay}/Data/$(basename "${archive}")"
    done
done
[[ -n "${data_view}" ]] || for archive in "${source_game}/Data/Skyrim - "*.bsa; do
    ln -sf "${archive}" "${overlay}/Data/$(basename "${archive}")"
done

cp -f "${ngio_dll}" "${overlay}/Data/SKSE/Plugins/NGIO-NG.dll"
cp -f "${address_lib}" "${overlay}/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin"
if [[ -n "${OGC_SWEEP_EXTRA_SKSE:-}" ]]; then
    IFS=: read -r -a extra_skse <<< "${OGC_SWEEP_EXTRA_SKSE}"
    for folder in "${extra_skse[@]}"; do
        [[ -d "${folder}" ]] || die "missing SKSE folder: ${folder}"
        cp -f "${folder}"/* "${overlay}/Data/SKSE/Plugins/"
    done
fi
raycast_config="${OGC_SWEEP_RAYCAST_CONFIG:-}"
if [[ -n "${raycast_config}" ]]; then
    [[ -f "${raycast_config}" ]] || die "missing ray-cast config: ${raycast_config}"
    raycast_section="$(grep -v '^\s*\[' "${raycast_config}")"
else
    raycast_section=$'Ray-cast-enabled = false\nGrass-cliffs-enabled = false\nRay-cast-mode = 0\nRay-cast-error-message = false'
fi
{
cat <<'INI'
[Debug]
Debug-Log-Enable = true
Asked-Enable-Raycast-Warning = true

[RayCastConfig]
INI
printf '%s\n\n' "${raycast_section}"
cat <<'INI'
[GrassConfig]
Super-dense-grass = false
Profiler-report = false
Use-grass-cache = true
Extend-grass-distance = false
INI
printf 'Extend-grass-count = %s\n' "${extend_grass_count}"
cat <<'INI'
Ensure-max-grass-types-setting = 0
Overwrite-grass-distance = -1
Overwrite-grass-fade-range = -1
Overwrite-min-grass-size = -1
Global-grass-scale = 1.0
Only-load-from-cache = false
Skip-pregenerate-world-spaces =
Only-pregenerate-world-spaces =
DynDOLOD-Grass-Mode = 0
Max-Failures = 2
Freeze-check-enabled = true
Freeze-check-time = 90000
Updating-Cache = false
Load-from-BSA = false
INI
} > "${overlay}/Data/SKSE/Plugins/GrassControl.ini"

if [[ "${resume}" == 0 || ! -f "${overlay}/PrecacheGrass.txt" ]]; then
    : > "${overlay}/PrecacheGrass.txt"
fi

proton_env=(
    env
    STEAM_COMPAT_DATA_PATH="${prefix_root}"
    STEAM_COMPAT_CLIENT_INSTALL_PATH="${steam_root}"
    STEAM_COMPAT_APP_ID=489830
    SteamAppId=489830
    SteamGameId=489830
    WINEDEBUG=-all
    PROTON_NO_ESYNC=0
)
mkdir -p "${prefix_root}"
if [[ ! -d "${prefix_root}/pfx" ]]; then
    "${proton_env[@]}" "${proton_dir}/proton" run cmd.exe /c exit >/dev/null 2>&1 || true
fi
documents="${prefix_root}/pfx/drive_c/users/steamuser/Documents"
ini_dir="${documents}/My Games/Skyrim Special Edition"
mkdir -p "${ini_dir}"
cp -f "${project_root}/research/oracle/config/test/SkyrimPrefs.ini" "${ini_dir}/SkyrimPrefs.ini"
{
    cat "${project_root}/research/oracle/config/test/Skyrim.ini"
    printf '\n[General]\nsIntroSequence=\n\n[Bethesda.net]\nbEnablePlatform=0\n'
    [[ -z "${extra_ini}" ]] || printf '\n%s\n' "${extra_ini}"
} > "${ini_dir}/Skyrim.ini"
# Plugin list for the game's own loader: masters only, no Creation Club.
appdata="${prefix_root}/pfx/drive_c/users/steamuser/AppData/Local/Skyrim Special Edition"
mkdir -p "${appdata}"
# Wine matches file names case-insensitively, and the game writes Plugins.txt
# on exit. A stale Plugins.txt next to a new plugins.txt shadowed it once, and
# every mod plugin loaded as inactive. Remove every case variant first.
find "${appdata}" -maxdepth 1 -iname plugins.txt -delete
if [[ -n "${data_view}" ]]; then
    cp -f "${data_view}/plugins.txt" "${appdata}/Plugins.txt"
else
    printf '%s\n' ${plugins} | sed 's/^/*/' > "${appdata}/Plugins.txt"
fi

ngio_log="${documents}/My Games/Skyrim Special Edition/SKSE/NGIO-NG.log"
run_id="${OGC_SWEEP_RUN_ID:-$(date -u +%Y%m%dT%H%M%SZ)-engine-sweep}"
capture="${project_root}/captures/private/${run_id}"
mkdir -p "${capture}/launches"
{
    echo "plugins: ${plugins}"
    sha256sum "${source_game}/SkyrimSE.exe" "${ngio_dll}" "${address_lib}" \
        "${overlay}/Data/SKSE/Plugins/GrassControl.ini" "${ini_dir}/Skyrim.ini" "${ini_dir}/SkyrimPrefs.ini"
    sha256sum "${overlay}/Data/SKSE/Plugins/"*.dll
    if [[ -n "${data_view}" ]]; then
        echo "data view: ${data_view}"
        sha256sum "${data_view}/plugins.txt" "${data_view}/load-order.txt" "${data_view}/manifest.tsv"
    else
        for plugin in ${plugins}; do sha256sum "${source_game}/Data/${plugin}"; done
    fi
    echo "proton: ${proton_dir}"
} > "${capture}/inputs.txt"

kill_game() {
    WINEPREFIX="${prefix_root}/pfx" "${proton_dir}/files/bin/wineserver" -k >/dev/null 2>&1 || true
    sleep 3
}
trap kill_game EXIT INT TERM

finished=0
for launch in $(seq 1 "${max_launches}"); do
    stamp="$(date -u +%H%M%S)"
    echo "launch ${launch} at ${stamp}: $(wc -l < "${overlay}/PrecacheGrass.txt") progress entries, $(find "${overlay}/Data/Grass" -name '*.cgid' | wc -l) caches"
    # A previous launch's log may already say "finished successfully".
    rm -f "${ngio_log}"
    (
        cd "${overlay}"
        exec "${proton_env[@]}" "${proton_dir}/proton" run ./skse64_loader.exe
    ) > "${capture}/launches/${launch}-proton.log" 2>&1 &
    launcher=$!
    last_progress="$(wc -l < "${overlay}/PrecacheGrass.txt")"
    idle=0
    crash_marker="${capture}/launches/${launch}-started"
    touch "${crash_marker}"
    while kill -0 "${launcher}" 2>/dev/null || pgrep -f 'SkyrimSE.exe' >/dev/null; do
        sleep 10
        if [[ -f "${ngio_log}" ]] && grep -q "finished successfully" "${ngio_log}"; then
            finished=1
            break
        fi
        now="$(wc -l < "${overlay}/PrecacheGrass.txt")"
        if [[ "${now}" == "${last_progress}" ]]; then
            idle=$((idle + 10))
        else
            idle=0
            last_progress="${now}"
        fi
        # A crash logger writes its report and may then leave the game hung.
        crash_log="$(find "${ngio_log%/*}" -maxdepth 1 -name 'crash-*.log' -newer "${crash_marker}" | head -1)"
        if [[ -n "${crash_log}" ]]; then
            sleep 2
            cp -f "${crash_log}" "${capture}/launches/${launch}-$(basename "${crash_log}")"
            echo "  crash report ${crash_log##*/}; restarting"
            break
        fi
        # NGIO's own freeze check is 90 s; give the engine more before restarting.
        if (( idle >= 300 )); then
            echo "  no progress for ${idle}s; restarting"
            break
        fi
    done
    [[ -f "${ngio_log}" ]] && cp -f "${ngio_log}" "${capture}/launches/${launch}-NGIO-NG.log"
    kill_game
    wait "${launcher}" 2>/dev/null || true
    if [[ "${finished}" == 1 ]]; then
        break
    fi
done
trap - EXIT INT TERM

[[ -f "${overlay}/PrecacheGrass.txt" ]] && cp -f "${overlay}/PrecacheGrass.txt" "${capture}/PrecacheGrass.txt"
rm -rf "${capture}/Grass"
cp -a "${overlay}/Data/Grass" "${capture}/Grass"
(cd "${capture}/Grass" && find . -type f -printf '%P\n' | LC_ALL=C sort | xargs -d '\n' sha256sum) > "${capture}/Grass.sha256"
echo "finished=${finished} launches=${launch} caches=$(find "${capture}/Grass" -name '*.cgid' | wc -l) fails=$(find "${capture}/Grass" -name '*.fail' | wc -l)"
echo "capture: ${capture}"
[[ "${finished}" == 1 ]]
