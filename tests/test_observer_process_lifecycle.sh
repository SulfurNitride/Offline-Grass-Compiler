#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
lifecycle="${project_root}/scripts/observer-process-lifecycle.sh"
source "${lifecycle}"

# Production lifecycle code may poll with kill -0, but it must never signal a
# numeric PID. The scanner's held-pidfd path is the only signal boundary.
if grep -Eq 'kill[[:space:]]+-(TERM|KILL)|kill[[:space:]]+"' "${lifecycle}"; then
    echo "lifecycle contains a numeric TERM/KILL path" >&2
    exit 1
fi
grep -q 'export STEAM_COMPAT_DATA_PATH=' \
    "${project_root}/scripts/run-oracle-collision-isolated.sh"
grep -q 'export WINEPREFIX=' \
    "${project_root}/scripts/run-oracle-collision-isolated.sh"

resistant_marker_dir="$(mktemp -d)"
resistant_signal_marker="${resistant_marker_dir}/signal"
resistant_wait_marker="${resistant_marker_dir}/wait"
resistant_output="$(bash -c '
    source "$1/scripts/observer-process-lifecycle.sh"
    signal_marker="$2"
    wait_marker="$3"
    OBSERVER_CLEANUP_INTERVAL_SECONDS=0.001
    observer_child_reaped_or_gone() { return 1; }
    wait() { : >"${wait_marker}"; return 1; }
    kill() {
        if [[ "$1" == -TERM || "$1" == -KILL ]]; then
            : >"${signal_marker}"
            return 99
        fi
        return 0
    }
    observer_wait_process_exit_bounded 424242 2
' bash-harness "${project_root}" "${resistant_signal_marker}" \
    "${resistant_wait_marker}" 2>&1 || true)"
if [[ -e "${resistant_signal_marker}" || -e "${resistant_wait_marker}" ]]; then
    echo "bounded helper attempted an unproven numeric signal or wait" >&2
    echo "${resistant_output}" >&2
    exit 1
fi

escalation_marker="${resistant_marker_dir}/observer-signal"
escalation_wait_marker="${resistant_marker_dir}/observer-wait"
bash -c '
    source "$1/scripts/observer-process-lifecycle.sh"
    signal_marker="$2"
    wait_marker="$3"
    observer_child_reaped_or_gone() { return 1; }
    wait() { : >"${wait_marker}"; return 1; }
    kill() {
        if [[ "$1" == -TERM || "$1" == -KILL ]]; then
            : >"${signal_marker}"
            return 99
        fi
        return 0
    }
    observer_wait_and_escalate 424243 2 || true
' bash-harness "${project_root}" "${escalation_marker}" \
    "${escalation_wait_marker}" >/dev/null 2>&1
if [[ -e "${escalation_marker}" || -e "${escalation_wait_marker}" ]]; then
    echo "external observer path signaled or waited on an unproven PID" >&2
    exit 1
fi

launcher_marker="${resistant_marker_dir}/launcher-signal"
launcher_wait_marker="${resistant_marker_dir}/launcher-wait"
bash -c '
    source "$1/scripts/observer-process-lifecycle.sh"
    signal_marker="$2"
    wait_marker="$3"
    observer_child_reaped_or_gone() { return 1; }
    wait() { : >"${wait_marker}"; return 1; }
    kill() {
        if [[ "$1" == -TERM || "$1" == -KILL ]]; then
            : >"${signal_marker}"
            return 99
        fi
        return 0
    }
    observer_prefix_verify_identity() { return 1; }
    launcher_pid=424244
    launcher_starttime=123
    external_capture_pid=""
    runtime_root=""
    prefix_root=""
    prefix_pfx=""
    OBSERVER_RUNNER_CLEANUP_DONE=0
    OBSERVER_RUNNER_CLEANUP_RUNNING=0
    OBSERVER_RUNNER_CLEANUP_STATUS=125
    observer_runner_cleanup 0 || true
' bash-harness "${project_root}" "${launcher_marker}" \
    "${launcher_wait_marker}" >/dev/null 2>&1
if [[ -e "${launcher_marker}" || -e "${launcher_wait_marker}" ]]; then
    echo "launcher path signaled or waited on an unproven PID" >&2
    exit 1
fi

rm -rf -- "${resistant_marker_dir}"

# A real child which ignores TERM is observed only for the bounded window;
# this test owns its cleanup and therefore may signal it outside production
# lifecycle code.
bash -c 'trap "" TERM; while :; do :; done' &
observer_pid="$!"
sleep 0.1
if observer_wait_and_escalate "${observer_pid}" 1; then
    echo "TERM-ignoring observer was reported complete without scanner cleanup" >&2
    kill -KILL "${observer_pid}" 2>/dev/null || true
    wait "${observer_pid}" 2>/dev/null || true
    exit 1
fi
if [[ "${OBSERVER_WAIT_REAPED}" == 1 ||
    "${OBSERVER_WAIT_STATUS}" != 124 ]]; then
    echo "bounded observer wait did not preserve live tracking state" >&2
    kill -KILL "${observer_pid}" 2>/dev/null || true
    wait "${observer_pid}" 2>/dev/null || true
    exit 1
fi
kill -KILL "${observer_pid}" 2>/dev/null || true
wait "${observer_pid}" 2>/dev/null || true

echo "Observer lifecycle bounded no-signal tests passed"
