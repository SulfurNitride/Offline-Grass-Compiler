#!/usr/bin/env bash

# Source-only helper for the runner's external observer. The caller must be
# the parent shell of the observer so wait(1) can reap the exact child PID.

observer_remove_ownership_metadata()
{
    local capture_directory="$1"
    if [[ -z "${capture_directory}" || -L "${capture_directory}" ||
        ! -d "${capture_directory}" ]]; then
        return 2
    fi
    if [[ -e "${capture_directory}/ProcessOwnership.json" ||
        -L "${capture_directory}/ProcessOwnership.json" ]]; then
        rm -f -- "${capture_directory}/ProcessOwnership.json"
    fi
    [[ ! -e "${capture_directory}/ProcessOwnership.json" &&
        ! -L "${capture_directory}/ProcessOwnership.json" ]]
}

observer_cleanup_capture_transaction()
{
    local capture_loaded_window="$1"
    local diagnose_process_ownership="$2"
    local capture_directory="$3"
    local external_capture_complete="$4"
    local runner_final_success="$5"
    if [[ ( "${capture_loaded_window}" == 1 ||
        "${diagnose_process_ownership}" == 1 ) &&
        ( "${external_capture_complete}" != 1 ||
          "${runner_final_success}" != 1 ) ]]; then
        if [[ "${capture_loaded_window}" == 1 ]]; then
            cmake -E remove -f \
                "${capture_directory}/LoadedCodeWindow.json" \
                "${capture_directory}/loaded-window-00B21760.bin" \
                >/dev/null 2>&1 || true
        elif [[ "${diagnose_process_ownership}" == 1 ]]; then
            observer_remove_ownership_metadata "${capture_directory}" || true
        fi
    fi
}

observer_runner_cleanup()
{
    local abnormal_exit="${1:-1}"
    if [[ -n "${external_capture_pid:-}" ]]; then
        observer_wait_and_escalate "${external_capture_pid}" 20 || true
        if [[ "${OBSERVER_WAIT_ESCALATED:-0}" == 1 ]]; then
            record_external_failure "observer was terminated during runner cleanup"
        fi
        external_capture_pid=""
    fi
    if [[ "${abnormal_exit}" == 1 ]]; then
        observer_cleanup_capture_transaction \
            "${capture_loaded_window}" "${diagnose_process_ownership}" \
            "${capture_directory}" "${external_capture_complete}" "${runner_final_success}"
    fi
    if [[ -n "${launcher_pid:-}" ]]; then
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
        launcher_pid=""
    fi
    if [[ -d "${prefix_pfx:-}" ]]; then
        WINEPREFIX="${prefix_pfx}" "${wineserver_bin}" -k >/dev/null 2>&1 || true
    fi
}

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
