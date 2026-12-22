#!/usr/bin/env bash
# Trace the engine's grass candidate loop for one Tamriel cell.
#
# Reuses the overlay and Proton prefix left by run-engine-reference-sweep.sh
# (so the same plugins, data view and INIs apply). NGIO is swapped out for a
# GrassOracle build, whose Stage 1 fixture loads GRASS_ORACLE_FIXTURE_CELL from
# the main menu and logs every position, lighting, rotation and height draw,
# every slope-passing candidate and every committed record.
#
# With OGC_CELL_TRACE_NGIO_PROGRESS=FILE, NGIO stays loaded and resumes from
# FILE (a PrecacheGrass.txt), the fixture is disabled, and the hooks log NGIO's
# own generation of the cell instead.
#
# Usage: run-engine-cell-trace.sh GRASSORACLE_DLL X,Y CAPTURE_NAME
set -euo pipefail
die() { echo "engine-cell-trace: $*" >&2; exit 1; }
[[ $# == 3 ]] || die "usage: $0 GRASSORACLE_DLL X,Y CAPTURE_NAME"
oracle_dll="$1"; cell="$2"; name="$3"
project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
runtime_root="${project_root}/runtime/private"
overlay="${runtime_root}/sweep-game"
prefix_root="${runtime_root}/compatdata-sweep"
steam_root="${HOME}/.local/share/Steam"
proton_dir="${OGC_SWEEP_PROTON:-${steam_root}/compatibilitytools.d/GE-Proton10-34}"
plugins_dir="${overlay}/Data/SKSE/Plugins"
skse_logs="${prefix_root}/pfx/drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE"
capture="${project_root}/captures/private/${name}"
[[ -f "${oracle_dll}" && -d "${plugins_dir}" ]] || die "missing GrassOracle DLL or sweep overlay"
mkdir -p "${capture}"

held="${runtime_root}/cell-trace-held"
mkdir -p "${held}"
restore() {
    WINEPREFIX="${prefix_root}/pfx" "${proton_dir}/files/bin/wineserver" -k >/dev/null 2>&1 || true
    rm -f "${plugins_dir}/GrassOracle.dll"
    [[ -f "${held}/NGIO-NG.dll" ]] && mv -f "${held}/NGIO-NG.dll" "${plugins_dir}/NGIO-NG.dll"
    if [[ -d "${held}/Grass" ]]; then
        rm -rf "${overlay}/Data/Grass"
        mv "${held}/Grass" "${overlay}/Data/Grass"
    fi
}
trap restore EXIT INT TERM
ngio_progress="${OGC_CELL_TRACE_NGIO_PROGRESS:-}"
extra_env=()
if [[ -n "${ngio_progress}" ]]; then
    [[ -f "${plugins_dir}/NGIO-NG.dll" ]] || die "NGIO mode needs NGIO-NG.dll in the overlay"
    cp -f "${ngio_progress}" "${overlay}/PrecacheGrass.txt"
    extra_env=(GRASS_ORACLE_NO_FIXTURE=1)
else
    [[ -f "${plugins_dir}/NGIO-NG.dll" ]] && mv -f "${plugins_dir}/NGIO-NG.dll" "${held}/NGIO-NG.dll"
fi
[[ -n "${OGC_CELL_TRACE_NO_ORACLE:-}" ]] || cp -f "${oracle_dll}" "${plugins_dir}/GrassOracle.dll"
[[ -d "${overlay}/Data/Grass" ]] && mv "${overlay}/Data/Grass" "${held}/Grass"
mkdir -p "${overlay}/Data/Grass"
# OGC_CELL_TRACE_SEED_GRASS=DIR starts the run with DIR's grass files in place.
[[ -n "${OGC_CELL_TRACE_SEED_GRASS:-}" ]] && cp -a "${OGC_CELL_TRACE_SEED_GRASS}/." "${overlay}/Data/Grass/"
rm -f "${skse_logs%/Skyrim Special Edition/SKSE}/Skyrim.INI/SKSE/GrassOracle.log"

world="${OGC_CELL_TRACE_WORLD:-Tamriel}"
leaf="${world}x$(printf '%04d' "${cell%,*}" | sed 's/^-/-/')y$(printf '%04d' "${cell#*,}")"
echo "tracing ${world} (${cell}); waiting for ${leaf}.cgid"
(
    cd "${overlay}"
    exec env STEAM_COMPAT_DATA_PATH="${prefix_root}" STEAM_COMPAT_CLIENT_INSTALL_PATH="${steam_root}" \
        STEAM_COMPAT_APP_ID=489830 SteamAppId=489830 SteamGameId=489830 WINEDEBUG=-all \
        GRASS_ORACLE_FIXTURE_CELL="${cell}" GRASS_ORACLE_TRACE_LIMIT=10000000 "${extra_env[@]}" \
        "${proton_dir}/proton" run ./skse64_loader.exe
) > "${capture}/proton.log" 2>&1 &
deadline=$((SECONDS + 600))
written=""
while (( SECONDS < deadline )); do
    sleep 5
    if [[ -z "${written}" ]] && compgen -G "${overlay}/Data/Grass/${leaf}*.cgid" >/dev/null; then
        written="${SECONDS}"
        echo "  ${leaf} written after ${SECONDS}s"
    fi
    # Give the rest of the loaded grid time to finish once the cell is written.
    [[ -n "${written}" ]] && (( SECONDS - written >= 30 )) && break
    pgrep -f SkyrimSE.exe >/dev/null || { (( SECONDS > 60 )) && break; }
done
cp -f "${skse_logs%/Skyrim Special Edition/SKSE}/Skyrim.INI/SKSE/GrassOracle.log" "${capture}/GrassOracle.log" 2>/dev/null || echo "  no GrassOracle.log"
cp -a "${overlay}/Data/Grass" "${capture}/Grass"
ngio_log="${skse_logs}/NGIO-NG.log"
[[ -n "${ngio_progress}" && -f "${ngio_log}" ]] && cp -f "${ngio_log}" "${capture}/NGIO-NG.log"
rm -f "${overlay}/PrecacheGrass.txt"
echo "capture: ${capture} ($(find "${capture}/Grass" -name '*.cgid' | wc -l) leaves)"
