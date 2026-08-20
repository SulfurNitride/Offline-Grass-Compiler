#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "${project_root}/scripts/observer-process-lifecycle.sh"

bash -c 'trap "" TERM; while :; do :; done' &
observer_pid="$!"
sleep 0.2
observer_wait_and_escalate "${observer_pid}" 2
if [[ "${OBSERVER_WAIT_ESCALATED}" != 1 ||
    "${OBSERVER_WAIT_STATUS}" == 0 ]]; then
    echo "TERM-ignoring observer was not escalated and reaped" >&2
    exit 1
fi

echo "Observer lifecycle escalation test passed"
