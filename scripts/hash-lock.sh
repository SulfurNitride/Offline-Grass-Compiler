#!/bin/bash
# Output lock: builds every mode on each test load order and compares the
# result with scripts/hash-lock.tsv. A refactor step is done only when every
# row still matches.
#
# Usage: scripts/hash-lock.sh [--windows] [--update] [--list NAME] [--mode MODE] [--jobs N]
#   --windows   run build/offline-win/offline_compile_plan.exe under Wine
#               (default: the Linux build, $OGC_LINUX_BIN or
#               build/offline-sep12/offline_compile_plan)
#   --update    write the fingerprints measured into hash-lock.tsv instead
#               of comparing (only when an output change is intended)
#   --list      only this load order (frostbound, large, vanilla5)
#   --mode      only this mode (see mode_arguments below)
#   --jobs      rows built at the same time (default 5; 1 for clean timings)
#
# The load orders are private argument files (plugins and asset sources of a
# local MO2 instance), not in the repository; set OGC_LIST_<name> to use
# other paths. A missing one is a failure: an unchecked row is not a match.
#
# Columns: files fingerprint = sha256 over the sorted `sha256sum` lines of
# every file in the Grass folder, first 16 hex digits; file count; events
# fingerprint = the same over the NDJSON output without timings, progress,
# versions and paths (scripts/hash-lock-events.py; Linux build only).
#
# Wine: stdout goes to a file (never /dev/null: Wine hangs); the output path
# is given as Z:\... because Windows does not take /tmp/... as absolute.
set -uo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "${root}"

windows=0; update=0; jobs=5; only_list=""; only_mode=""
while [ $# -gt 0 ]; do
    case "$1" in
        --windows) windows=1 ;;
        --update) update=1 ;;
        --jobs) jobs="$2"; shift ;;
        --list) only_list="$2"; shift ;;
        --mode) only_mode="$2"; shift ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
    shift
done

declare -A lists=(
    [frostbound]="${OGC_LIST_frostbound:-captures/private/stage2/frostbound-args.txt}"
    [large]="${OGC_LIST_large:-captures/private/stage2/bench/big-args.txt}"
    [vanilla5]="${OGC_LIST_vanilla5:-captures/private/stage2/improved-audit/vanilla5-args.txt}"
)
# NGIO ray-cast settings used for the object-aware rows (NGIO's defaults plus
# its default cliff forms).
ray_args="${OGC_RAY_ARGS:-captures/private/stage2/bench/ray-args.txt}"
expected="${root}/scripts/hash-lock.tsv"
platform=$([ ${windows} = 1 ] && echo windows || echo linux)
runs="${root}/build/hash-lock-runs"
mkdir -p "${runs}"
[ -f "${ray_args}" ] || { echo "FAIL  no argument file ${ray_args}"; exit 1; }
mapfile -t ray < "${ray_args}"

if [ ${windows} = 1 ]; then
    compiler=(wine "${root}/build/offline-win/offline_compile_plan.exe")
else
    compiler=("${OGC_LINUX_BIN:-${root}/build/offline-sep12/offline_compile_plan}")
fi

all_modes=(vanilla-stock vanilla ngio cliffs improved ngio-options improved-options)
# vanilla, ngio, cliffs and improved are the plugin's modes with default
# settings; the others cover the options a user can change (vanilla-stock
# first: it is the slowest).
mode_arguments() {
    case "$1" in
        vanilla) m=(--mode engine-matching --ngio-extend-grass-count) ;;
        ngio) m=(--mode object-aware --ngio-extend-grass-count "${ray[@]}") ;;
        cliffs) m=(--mode object-aware --ngio-extend-grass-count "${ray[@]}" --ngio-grass-cliffs) ;;
        improved) m=(--mode object-aware --ngio-extend-grass-count "${ray[@]}" --improved) ;;
        vanilla-stock) m=(--mode engine-matching --threads 3) ;;
        ngio-options) m=(--mode object-aware --skip-unreadable-grass-models
            --ngio-ray-height 200 --ngio-ray-depth 20 --ngio-ray-width 40
            --ngio-ray-width-multiplier 0.5 --ngio-collision-layers "1 13"
            --ngio-ignore-forms "13303:Skyrim.esm;B8D38:Skyrim.esm"
            --min-grass-size 40 --max-grass-types-per-texture 3
            --texture-pct-threshold 0.2) ;;
        improved-options) m=(--mode object-aware --ngio-extend-grass-count "${ray[@]}" --improved
            --improved-footprint 0.6 --improved-no-trunks --improved-no-visual) ;;
        *) echo "unknown mode: $1" >&2; exit 2 ;;
    esac
}

# One row: prints its line and writes "list mode files-hash count events-hash
# status" to ${runs}/<platform>-<list>-<mode>.row.
run_row() {
    local list="$1" mode="$2" args="${lists[$1]}" run out start code seconds files hash events leftover want got status m
    local row="${runs}/${platform}-${list}-${mode}.row"
    if [ ! -f "${args}" ]; then
        echo "FAIL  ${list} ${mode}: no argument file ${args}"
        echo "${list} ${mode} - - - FAIL" > "${row}"
        return 0
    fi
    mode_arguments "${mode}"
    run="${runs}/${platform}-${list}-${mode}"
    rm -rf "${run}"; mkdir -p "${run}"
    out="${run}/Grass"
    [ ${windows} = 1 ] && out="Z:${run//\//\\}\\Grass"
    start=$(date +%s.%N)
    WINEDEBUG=-all "${compiler[@]}" "${m[@]}" --generate-grass "${out}" "@${args}" \
        > "${run}/out.ndjson" 2> "${run}/err.txt"
    code=$?
    seconds=$(awk "BEGIN{printf \"%.1f\", $(date +%s.%N) - ${start}}")
    files=$(find "${run}/Grass" -maxdepth 1 -type f 2>/dev/null | wc -l)
    hash=$(cd "${run}/Grass" 2>/dev/null && find . -type f | LC_ALL=C sort |
        xargs -d '\n' sha256sum | sha256sum | cut -c1-16)
    leftover=$(find "${run}/Grass" -mindepth 1 -name '.ogc*' 2>/dev/null | wc -l)
    events="-"
    [ ${windows} = 0 ] && events=$(python3 "${root}/scripts/hash-lock-events.py" "${run}/out.ndjson")
    rm -rf "${run}/Grass"
    want=$(awk -v l="${list}" -v m="${mode}" '$1==l && $2==m {print $3" "$4" "$5}' "${expected}" 2>/dev/null)
    [ ${windows} = 1 ] && [ -n "${want}" ] && want="${want% *} -"
    got="${hash:--} ${files} ${events:--}"
    if [ ${code} != 0 ] || [ "${leftover}" != 0 ] || [ "${files}" = 0 ] || [ -z "${events}" ]; then
        status=FAIL
    elif [ ${update} = 1 ]; then
        status=SET
    elif [ -z "${want}" ]; then
        status=NEW
    elif [ "${want}" = "${got}" ]; then
        status=OK
    else
        status=DIFF
    fi
    echo "${list} ${mode} ${got} ${status}" > "${row}"
    printf "%-5s %-10s %-16s exit %s files %6s hash %s events %s  %6s s%s\n" "${status}" \
        "${list}" "${mode}" "${code}" "${files}" "${hash}" "${events}" "${seconds}" \
        "$([ "${status}" = DIFF ] && echo "  (expected ${want})")"
    [ "${leftover}" != 0 ] && echo "      ${leftover} staging entries left in Grass"
    [ ${code} != 0 ] && grep -m2 '"error"' "${run}/out.ndjson" | cut -c1-300
    return 0
}

results=()
for list in large frostbound vanilla5; do
    [ -n "${only_list}" ] && [ "${only_list}" != "${list}" ] && continue
    for mode in "${all_modes[@]}"; do
        [ -n "${only_mode}" ] && [ "${only_mode}" != "${mode}" ] && continue
        while [ "$(jobs -rp | wc -l)" -ge "${jobs}" ]; do wait -n; done
        rm -f "${runs}/${platform}-${list}-${mode}.row"
        results+=("${runs}/${platform}-${list}-${mode}.row")
        run_row "${list}" "${mode}" &
    done
done
wait
[ ${#results[@]} = 0 ] && { echo "no row selected" >&2; exit 2; }
total=${#results[@]}
good=$(cat "${results[@]}" 2>/dev/null | grep -cE ' (OK|SET)$')

if [ ${update} = 1 ] && [ "${good}" = "${total}" ] && [ "${total}" != 0 ]; then
    [ ${windows} = 1 ] && { echo "--update needs the Linux build (events column)" >&2; exit 2; }
    tmp="$(mktemp)"
    {
        printf '# list\tmode\tfiles-hash\tfiles\tevents-hash   (written by scripts/hash-lock.sh --update)\n'
        { grep -v '^#' "${expected}" 2>/dev/null | tr '\t' ' '; cat "${results[@]}" 2>/dev/null; } |
            awk '{row[$1"\t"$2]=$1"\t"$2"\t"$3"\t"$4"\t"$5} END {for (k in row) print row[k]}' | LC_ALL=C sort
    } > "${tmp}"
    mv "${tmp}" "${expected}"
    echo "wrote ${expected}"
fi
if [ "${good}" = "${total}" ] && [ "${total}" != 0 ]; then
    echo "hash lock: ${good} of ${total} rows match (${platform})"
else
    echo "hash lock: FAILED, only ${good} of ${total} rows match (${platform})"
    exit 1
fi
