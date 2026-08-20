#!/usr/bin/env bash

# Source-only helper for the runner's external observer. The caller must be
# the parent shell of the observer so wait(1) can reap the exact child PID.

observer_wait_and_escalate()
{
    local observer_pid="$1"
    local grace_iterations="${2:-20}"
    local escalated=0
    local status=0

    if [[ ! "${observer_pid}" =~ ^[1-9][0-9]*$ ||
        ! "${grace_iterations}" =~ ^[1-9][0-9]*$ ]]; then
        return 2
    fi
    if kill -0 "${observer_pid}" >/dev/null 2>&1; then
        kill -TERM "${observer_pid}" >/dev/null 2>&1 || true
        for _ in $(seq 1 "${grace_iterations}"); do
            if ! kill -0 "${observer_pid}" >/dev/null 2>&1; then
                break
            fi
            sleep 0.1
        done
        if kill -0 "${observer_pid}" >/dev/null 2>&1; then
            kill -KILL "${observer_pid}" >/dev/null 2>&1 || true
            escalated=1
        fi
    fi
    wait "${observer_pid}" >/dev/null 2>&1 || status=$?
    OBSERVER_WAIT_STATUS="${status}"
    OBSERVER_WAIT_ESCALATED="${escalated}"
    return 0
}
