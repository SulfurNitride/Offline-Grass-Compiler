#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
temporary="$(mktemp -d)"
trap 'rm -rf "${temporary}"' EXIT

runner="${project_root}/scripts/run-oracle-collision-isolated.sh"
grep -q 'observer_cleanup_capture_transaction' "${runner}"

set +e
bash -c '
    set -euo pipefail
    source "$1/scripts/observer-process-lifecycle.sh"
    capture_directory="$2"
    record_external_failure()
    {
        if [[ "${1}" == *"deferred"* ]]; then
            : >"${capture_directory}/observer-deferred.marker"
        fi
    }
    capture_loaded_window=0
    diagnose_process_ownership=1
    external_capture_complete=1
    runner_final_success=0
    launcher_pid=""
    prefix_pfx="$capture_directory/missing-prefix"
    wineserver_bin="true"
    printf "%s\\n" \
        "{\"schema\":1,\"event\":\"process-ownership-census\"}" \
        >"${capture_directory}/ProcessOwnership.json"
    bash -c "trap \"\" TERM; while :; do :; done" &
    external_capture_pid="$!"
    sleep 0.2
    trap "observer_runner_cleanup 1 || true; kill -KILL \"\${external_capture_pid}\" 2>/dev/null || true; wait \"\${external_capture_pid}\" 2>/dev/null || true" EXIT INT TERM
    kill -TERM $$
    exit 99
' bash-harness "${project_root}" "${temporary}"
status=$?
set -e
if [[ "${status}" != 99 ]]; then
    echo "runner-level abnormal harness returned ${status}, expected 99" >&2
    exit 1
fi
if [[ -e "${temporary}/ProcessOwnership.json" ||
    -L "${temporary}/ProcessOwnership.json" ]]; then
    echo "observer-ready ownership metadata survived abnormal cleanup" >&2
    exit 1
fi
if [[ ! -f "${temporary}/observer-deferred.marker" ]]; then
    echo "runner cleanup did not preserve the deferred exact-prefix observer path" >&2
    exit 1
fi

echo "Runner ownership transaction cleanup test passed"
