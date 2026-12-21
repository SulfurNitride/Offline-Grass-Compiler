#!/bin/bash
# Output lock for refactoring: builds every mode on each test load order and
# compares a fingerprint of the Grass folder with scripts/hash-lock.tsv.
# A refactor step is done only when every row still matches.
#
# Usage: scripts/hash-lock.sh [--windows] [--update] [--list NAME] [--mode MODE]
#   --windows   run build/offline-win/offline_compile_plan.exe under Wine
#               (default: the Linux build, $OGC_LINUX_BIN or
#               build/offline-sep12/offline_compile_plan)
#   --update    write the fingerprints measured into hash-lock.tsv instead
#               of comparing (only when an output change is intended)
#   --list      only this load order (frostbound, large, vanilla5)
#   --mode      only this mode (vanilla, ngio, cliffs, improved)
#
# The load orders are private argument files (plugins and asset sources of a
# local MO2 instance), not in the repository; set OGC_LIST_<name> to use
# other paths. Missing ones are skipped and reported.
#
# Fingerprint: sha256 over the sorted `sha256sum` lines of every file in the
# Grass folder (names included), first 16 hex digits.
#
# Wine: stdout goes to a file (never /dev/null: Wine hangs); the output path
# is given as Z:\... because Windows does not take /tmp/... as absolute.
set -uo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "${root}"

windows=0; update=0; only_list=""; only_mode=""
while [ $# -gt 0 ]; do
    case "$1" in
        --windows) windows=1 ;;
        --update) update=1 ;;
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
# NGIO ray-cast settings used for the Match NGIO, cliffs and Improved rows
# (NGIO's defaults plus its default cliff forms).
ray_args="${OGC_RAY_ARGS:-captures/private/stage2/bench/ray-args.txt}"
expected="${root}/scripts/hash-lock.tsv"
platform=$([ ${windows} = 1 ] && echo windows || echo linux)
runs="${root}/build/hash-lock-runs"
mkdir -p "${runs}"

if [ ${windows} = 1 ]; then
    compiler=(wine "${root}/build/offline-win/offline_compile_plan.exe")
else
    compiler=("${OGC_LINUX_BIN:-${root}/build/offline-sep12/offline_compile_plan}")
fi
mapfile -t ray < "${ray_args}"

declare -A measured
failures=0
for list in frostbound large vanilla5; do
    [ -n "${only_list}" ] && [ "${only_list}" != "${list}" ] && continue
    args="${lists[$list]}"
    if [ ! -f "${args}" ]; then
        echo "SKIP  ${list}: no argument file ${args}"
        continue
    fi
    for mode in vanilla ngio cliffs improved; do
        [ -n "${only_mode}" ] && [ "${only_mode}" != "${mode}" ] && continue
        case "${mode}" in
            vanilla) m=(--mode engine-matching --ngio-extend-grass-count) ;;
            ngio) m=(--mode object-aware --ngio-extend-grass-count "${ray[@]}") ;;
            cliffs) m=(--mode object-aware --ngio-extend-grass-count "${ray[@]}" --ngio-grass-cliffs) ;;
            improved) m=(--mode object-aware --ngio-extend-grass-count "${ray[@]}" --improved) ;;
        esac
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
        rm -rf "${run}/Grass"
        want=$(awk -v l="${list}" -v m="${mode}" '$1==l && $2==m {print $3" "$4}' "${expected}" 2>/dev/null)
        got="${hash} ${files}"
        measured["${list} ${mode}"]="${got}"
        if [ ${code} != 0 ] || [ "${leftover}" != 0 ]; then
            status=FAIL; failures=$((failures + 1))
        elif [ ${update} = 1 ]; then
            status=SET
        elif [ -z "${want}" ]; then
            status=NEW
        elif [ "${want}" = "${got}" ]; then
            status=OK
        else
            status=DIFF; failures=$((failures + 1))
        fi
        printf "%-5s %-10s %-8s exit %s files %6s hash %s  %6s s%s\n" "${status}" "${list}" \
            "${mode}" "${code}" "${files}" "${hash}" "${seconds}" \
            "$([ -n "${want}" ] && [ "${status}" = DIFF ] && echo "  (expected ${want})")"
        [ "${leftover}" != 0 ] && echo "      ${leftover} staging entries left in Grass"
        [ ${code} != 0 ] && grep -m2 '"error"' "${run}/out.ndjson" | cut -c1-300
    done
done

if [ ${update} = 1 ]; then
    tmp="$(mktemp)"
    {
        echo "# list	mode	fingerprint	files   (written by scripts/hash-lock.sh --update)"
        grep -v '^#' "${expected}" 2>/dev/null | while read -r l m h f; do
            [ -z "${measured["${l} ${m}"]+x}" ] && printf "%s\t%s\t%s\t%s\n" "$l" "$m" "$h" "$f"
        done
        for key in "${!measured[@]}"; do
            set -- ${key} ${measured[$key]}
            printf "%s\t%s\t%s\t%s\n" "$1" "$2" "$3" "$4"
        done
    } | { read -r header; echo "${header}"; LC_ALL=C sort; } > "${tmp}"
    mv "${tmp}" "${expected}"
    echo "wrote ${expected}"
fi
[ ${failures} = 0 ] && echo "hash lock: all rows match (${platform})" || echo "hash lock: ${failures} row(s) differ or failed (${platform})"
exit $([ ${failures} = 0 ] && echo 0 || echo 1)
