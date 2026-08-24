#!/usr/bin/env bash

# Source-only helper for the runner's external observer. The caller must be
# the parent shell of the observer so wait(1) can reap the exact child PID.

# Raw cgroup variables are deliberately not trusted from the environment.
# Only observer_enable_cgroup_scope, called by the admission runner after its
# inner systemd validation, enables scoped enumeration.
OBSERVER_CGROUP_SCOPE_ENABLED=0
OBSERVER_CGROUP_TRUSTED_PID=""
OBSERVER_CGROUP_TRUSTED_STARTTIME=""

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

observer_cleanup_prefix_scan_tool()
{
    if [[ -n "${OBSERVER_PREFIX_SCAN_TOOL:-}" ]]; then
        printf '%s\n' "${OBSERVER_PREFIX_SCAN_TOOL}"
        return 0
    fi
    local helper_directory
    helper_directory="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
    printf '%s\n' "${helper_directory}/observer-prefix-process-scan.py"
}

observer_prefix_scope_is_safe()
{
    local runtime_root_value="$1"
    local data_path="$2"
    local prefix_path="$3"
    local runtime_canonical data_canonical prefix_canonical
    if [[ -z "${runtime_root_value}" || -z "${data_path}" ||
        -z "${prefix_path}" || -L "${runtime_root_value}" ||
        -L "${data_path}" || -L "${prefix_path}" ||
        ! -d "${runtime_root_value}" ]]; then
        return 1
    fi
    runtime_canonical="$(realpath -e -- "${runtime_root_value}" 2>/dev/null || true)"
    data_canonical="$(realpath -m -- "${data_path}" 2>/dev/null || true)"
    prefix_canonical="$(realpath -m -- "${prefix_path}" 2>/dev/null || true)"
    if [[ -z "${runtime_canonical}" || -z "${data_canonical}" ||
        -z "${prefix_canonical}" ||
        "${data_canonical}" != "${runtime_canonical}/"* ||
        "${prefix_canonical}" != "${data_canonical}/"* ]]; then
        return 1
    fi
    OBSERVER_PREFIX_RUNTIME_ROOT="${runtime_canonical}"
    OBSERVER_PREFIX_DATA_PATH="${data_canonical}"
    OBSERVER_PREFIX_PATH="${prefix_canonical}"
    return 0
}

observer_prefix_scan()
{
    local output status=0
    local scanner proc_root uid_value
    local -a cgroup_args=()
    scanner="$(observer_cleanup_prefix_scan_tool)"
    proc_root="${OBSERVER_PROC_ROOT:-/proc}"
    uid_value="${OBSERVER_CURRENT_UID:-$(id -u)}"
    if [[ ! "${uid_value}" =~ ^[0-9]+$ || ! "${proc_root}" = /* ||
        ! -f "${scanner}" || -L "${scanner}" ]]; then
        return 2
    fi
    if [[ "${OBSERVER_CGROUP_SCOPE_ENABLED:-0}" == 1 ]]; then
        if [[ ! "${OBSERVER_CGROUP_DIR_FD:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_DEVICE:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_INODE:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_TRUSTED_PID:-}" =~ ^[1-9][0-9]*$ ||
            ! "${OBSERVER_CGROUP_TRUSTED_STARTTIME:-}" =~ ^[0-9]+$ ]]; then
            OBSERVER_PREFIX_SCAN_ERROR="incomplete held cgroup identity"
            return 2
        fi
        cgroup_args=(--cgroup-fd "${OBSERVER_CGROUP_DIR_FD}"
            --cgroup-device "${OBSERVER_CGROUP_DEVICE}"
            --cgroup-inode "${OBSERVER_CGROUP_INODE}"
            --trusted-pid "${OBSERVER_CGROUP_TRUSTED_PID}"
            --trusted-starttime "${OBSERVER_CGROUP_TRUSTED_STARTTIME}")
    fi
    output="$(python3 "${scanner}" scan "${proc_root}" "${uid_value}" \
        "${OBSERVER_PREFIX_RUNTIME_ROOT}" "${OBSERVER_PREFIX_DATA_PATH}" \
        "${OBSERVER_PREFIX_PATH}" "${cgroup_args[@]}" 2>&1)" || status=$?
    if [[ "${status}" != 0 ]]; then
        OBSERVER_PREFIX_SCAN_ERROR="${output}"
        return 1
    fi
    OBSERVER_PREFIX_IDENTITIES=()
    while IFS= read -r identity; do
        [[ -z "${identity}" ]] && continue
        if [[ ! "${identity}" =~ ^[1-9][0-9]*[[:space:]][0-9]+$ ]]; then
            OBSERVER_PREFIX_SCAN_ERROR="scanner emitted malformed identity"
            return 1
        fi
        OBSERVER_PREFIX_IDENTITIES+=("${identity}")
    done <<<"${output}"
    return 0
}

observer_prefix_signal_identity()
{
    local pid="$1"
    local starttime="$2"
    local signal_name="$3"
    local status=0
    local scanner proc_root uid_value output
    local -a cgroup_args=()
    if [[ ! "${pid}" =~ ^[1-9][0-9]*$ ||
        ! "${starttime}" =~ ^[0-9]+$ ||
        "${signal_name}" != TERM && "${signal_name}" != KILL ]]; then
        return 2
    fi
    scanner="$(observer_cleanup_prefix_scan_tool)"
    proc_root="${OBSERVER_PROC_ROOT:-/proc}"
    uid_value="${OBSERVER_CURRENT_UID:-$(id -u)}"
    if [[ "${OBSERVER_CGROUP_SCOPE_ENABLED:-0}" == 1 ]]; then
        if [[ ! "${OBSERVER_CGROUP_DIR_FD:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_DEVICE:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_INODE:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_TRUSTED_PID:-}" =~ ^[1-9][0-9]*$ ||
            ! "${OBSERVER_CGROUP_TRUSTED_STARTTIME:-}" =~ ^[0-9]+$ ]]; then
            OBSERVER_PREFIX_SCAN_ERROR="incomplete held cgroup identity"
            return 2
        fi
        cgroup_args=(--cgroup-fd "${OBSERVER_CGROUP_DIR_FD}"
            --cgroup-device "${OBSERVER_CGROUP_DEVICE}"
            --cgroup-inode "${OBSERVER_CGROUP_INODE}"
            --trusted-pid "${OBSERVER_CGROUP_TRUSTED_PID}"
            --trusted-starttime "${OBSERVER_CGROUP_TRUSTED_STARTTIME}")
    fi
    output="$(python3 "${scanner}" signal "${proc_root}" "${uid_value}" \
        "${OBSERVER_PREFIX_RUNTIME_ROOT}" "${OBSERVER_PREFIX_DATA_PATH}" \
        "${OBSERVER_PREFIX_PATH}" "${pid}" "${starttime}" "${signal_name}" \
        "${cgroup_args[@]}" \
        2>&1)" || status=$?
    if [[ "${status}" == 0 ]]; then
        return 0
    fi
    if [[ "${status}" == 1 ]]; then
        return 1
    fi
    OBSERVER_PREFIX_SCAN_ERROR="${output}"
    return 2
}

observer_prefix_verify_identity()
{
    local pid="$1"
    local starttime="$2"
    local status=0
    local scanner proc_root uid_value output
    local -a cgroup_args=()
    if [[ ! "${pid}" =~ ^[1-9][0-9]*$ ||
        ! "${starttime}" =~ ^[0-9]+$ ]]; then
        return 2
    fi
    scanner="$(observer_cleanup_prefix_scan_tool)"
    proc_root="${OBSERVER_PROC_ROOT:-/proc}"
    uid_value="${OBSERVER_CURRENT_UID:-$(id -u)}"
    if [[ "${OBSERVER_CGROUP_SCOPE_ENABLED:-0}" == 1 ]]; then
        if [[ ! "${OBSERVER_CGROUP_DIR_FD:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_DEVICE:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_INODE:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_TRUSTED_PID:-}" =~ ^[1-9][0-9]*$ ||
            ! "${OBSERVER_CGROUP_TRUSTED_STARTTIME:-}" =~ ^[0-9]+$ ]]; then
            OBSERVER_PREFIX_SCAN_ERROR="incomplete held cgroup identity"
            return 2
        fi
        cgroup_args=(--cgroup-fd "${OBSERVER_CGROUP_DIR_FD}"
            --cgroup-device "${OBSERVER_CGROUP_DEVICE}"
            --cgroup-inode "${OBSERVER_CGROUP_INODE}"
            --trusted-pid "${OBSERVER_CGROUP_TRUSTED_PID}"
            --trusted-starttime "${OBSERVER_CGROUP_TRUSTED_STARTTIME}")
    fi
    output="$(python3 "${scanner}" verify "${proc_root}" "${uid_value}" \
        "${OBSERVER_PREFIX_RUNTIME_ROOT}" "${OBSERVER_PREFIX_DATA_PATH}" \
        "${OBSERVER_PREFIX_PATH}" "${pid}" "${starttime}" \
        "${cgroup_args[@]}" 2>&1)" || status=$?
    if [[ "${status}" == 0 ]]; then
        return 0
    fi
    if [[ "${status}" == 1 ]]; then
        return 1
    fi
    OBSERVER_PREFIX_SCAN_ERROR="${output}"
    return 2
}

observer_process_starttime()
{
    local pid="$1"
    local starttime
    if [[ ! "${pid}" =~ ^[1-9][0-9]*$ || ! -r "/proc/${pid}/stat" ]]; then
        return 1
    fi
    starttime="$(awk '{
        separator = 0
        for (offset = length($0); offset > 1; --offset) {
            if (substr($0, offset, 2) == ") ") {
                separator = offset
                break
            }
        }
        if (separator != 0) {
            rest = substr($0, separator + 2)
            count = split(rest, fields, /[[:space:]]+/)
            if (count >= 20) print fields[20]
        }
    }' "/proc/${pid}/stat" 2>/dev/null || true)"
    if [[ ! "${starttime}" =~ ^[0-9]+$ ]]; then
        return 1
    fi
    printf '%s\n' "${starttime}"
}

observer_enable_cgroup_scope()
{
    local helper_directory helper output relative device inode
    local trusted_starttime
    if [[ -z "${OBSERVER_CGROUP_SCOPE_UNIT:-}" ||
        ! "${OBSERVER_CGROUP_SCOPE_UNIT}" =~ ^ogc-large-ref-merge-[0-9]{8}T[0-9]{6}Z-[0-9]+-[0-9]+\.service$ ||
        ! "${OBSERVER_CGROUP_DIR_FD:-}" =~ ^[0-9]+$ ||
        ! "${OBSERVER_CGROUP_DEVICE:-}" =~ ^[0-9]+$ ||
        ! "${OBSERVER_CGROUP_INODE:-}" =~ ^[0-9]+$ ||
        -z "${OBSERVER_CGROUP_PATH:-}" ]]; then
        return 1
    fi
    if ! stat -Lc '%d:%i' "/proc/self/fd/${OBSERVER_CGROUP_DIR_FD}" 2>/dev/null |
        grep -qx "${OBSERVER_CGROUP_DEVICE}:${OBSERVER_CGROUP_INODE}"; then
        return 1
    fi
    if ! grep -qxF "$$" "/proc/$$/fd/${OBSERVER_CGROUP_DIR_FD}/cgroup.procs" 2>/dev/null; then
        return 1
    fi
    helper_directory="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
    helper="${helper_directory}/observer-cgroup-scope.py"
    output="$(python3 "${helper}" "${OBSERVER_CGROUP_SCOPE_UNIT}")" || return 1
    if [[ "$(printf '%s\n' "${output}" | wc -l)" != 1 ]]; then
        return 1
    fi
    read -r relative device inode <<<"${output}"
    if [[ "${relative}" != "${OBSERVER_CGROUP_PATH}" ||
        "${device}" != "${OBSERVER_CGROUP_DEVICE}" ||
        "${inode}" != "${OBSERVER_CGROUP_INODE}" ]]; then
        return 1
    fi
    trusted_starttime="$(observer_process_starttime "$$" || true)"
    if [[ ! "${trusted_starttime}" =~ ^[0-9]+$ ]]; then
        return 1
    fi
    OBSERVER_CGROUP_TRUSTED_PID="$$"
    OBSERVER_CGROUP_TRUSTED_STARTTIME="${trusted_starttime}"
    OBSERVER_CGROUP_SCOPE_ENABLED=1
    export OBSERVER_CGROUP_SCOPE_ENABLED OBSERVER_CGROUP_TRUSTED_PID
    export OBSERVER_CGROUP_TRUSTED_STARTTIME
    return 0
}

observer_child_reaped_or_gone()
{
    local child_pid="$1"
    local state
    if [[ ! "${child_pid}" =~ ^[1-9][0-9]*$ ]]; then
        return 1
    fi
    if ! kill -0 "${child_pid}" >/dev/null 2>&1; then
        return 0
    fi
    if [[ ! -r "/proc/${child_pid}/stat" ]]; then
        return 1
    fi
    state="$(awk '{
        separator = 0
        for (offset = length($0); offset > 1; --offset) {
            if (substr($0, offset, 2) == ") ") {
                separator = offset
                break
            }
        }
        if (separator != 0) print substr($0, separator + 2, 1)
    }' "/proc/${child_pid}/stat" 2>/dev/null || true)"
    [[ "${state}" == Z ]]
}

observer_reap_child_if_safe()
{
    local child_pid="$1"
    local status=0
    if ! observer_child_reaped_or_gone "${child_pid}"; then
        return 1
    fi
    wait "${child_pid}" >/dev/null 2>&1 || status=$?
    OBSERVER_WAIT_STATUS="${status}"
    return 0
}

observer_wait_process_exit_bounded()
{
    local process_pid="$1"
    local grace_ticks="${2:-20}"
    local interval="${OBSERVER_CLEANUP_INTERVAL_SECONDS:-0.1}"
    if [[ ! "${process_pid}" =~ ^[1-9][0-9]*$ ||
        ! "${grace_ticks}" =~ ^[1-9][0-9]*$ ]]; then
        return 2
    fi
    OBSERVER_WAIT_STATUS=124
    OBSERVER_WAIT_REAPED=0
    OBSERVER_WAIT_ESCALATED=0
    for _ in $(seq 1 "${grace_ticks}"); do
        if observer_child_reaped_or_gone "${process_pid}"; then
            observer_reap_child_if_safe "${process_pid}" || return 1
            OBSERVER_WAIT_REAPED=1
            OBSERVER_WAIT_STATUS="${OBSERVER_WAIT_STATUS:-0}"
            return 0
        fi
        sleep "${interval}"
    done
    # Signaling is deliberately deferred to observer-prefix-process-scan.py.
    # This bounded read-only wait must never signal a numeric PID: the PID may
    # have been reused between the last poll and a hypothetical kill.
    return 1
}

observer_wait_tagged_helper()
{
    local process_pid="$1"
    local label="$2"
    local grace_ticks="${3:-${OBSERVER_HELPER_GRACE_TICKS:-100}}"
    local status=0 verify_status=0
    OBSERVER_TAGGED_HELPER_LABEL="${label}"
    OBSERVER_TAGGED_HELPER_TIMED_OUT=0
    OBSERVER_TAGGED_HELPER_PID="${process_pid}"
    OBSERVER_TAGGED_HELPER_STARTTIME="$(observer_process_starttime "${process_pid}" || true)"
    if [[ ! "${OBSERVER_TAGGED_HELPER_STARTTIME}" =~ ^[0-9]+$ ]]; then
        OBSERVER_TAGGED_HELPER_IDENTITY_ERROR=1
    else
        OBSERVER_TAGGED_HELPER_IDENTITY_ERROR=0
        observer_prefix_verify_identity \
            "${process_pid}" "${OBSERVER_TAGGED_HELPER_STARTTIME}" || verify_status=$?
        if [[ "${verify_status}" == 2 ]]; then
            OBSERVER_TAGGED_HELPER_IDENTITY_ERROR=1
        fi
    fi
    observer_wait_process_exit_bounded "${process_pid}" "${grace_ticks}" || status=$?
    if [[ "${OBSERVER_WAIT_REAPED:-0}" != 1 ]]; then
        OBSERVER_TAGGED_HELPER_TIMED_OUT=1
        OBSERVER_PREFIX_SCAN_ERROR="${label} exceeded its bounded lifetime"
        return 1
    fi
    OBSERVER_TAGGED_HELPER_PID=""
    OBSERVER_TAGGED_HELPER_STARTTIME=""
    [[ "${status}" == 0 && "${OBSERVER_WAIT_STATUS:-125}" == 0 ]]
}

observer_run_tagged_helper()
{
    local label="$1"
    shift
    local process_pid
    if [[ -z "${label}" || "$#" == 0 ]]; then
        return 2
    fi
    ( "$@" ) >/dev/null 2>&1 &
    process_pid="$!"
    observer_wait_tagged_helper \
        "${process_pid}" "${label}" "${OBSERVER_HELPER_GRACE_TICKS:-100}"
}

observer_run_wineserver_action()
{
    local action="$1"
    local process_pid starttime verify_status=0
    local status=0
    OBSERVER_WINESERVER_HELPER_TIMED_OUT=0
    OBSERVER_WINESERVER_HELPER_IDENTITY_ERROR=0
    OBSERVER_WINESERVER_HELPER_PID=""
    OBSERVER_WINESERVER_HELPER_STARTTIME=""
    if [[ "${action}" != -k && "${action}" != -w ||
        -z "${prefix_pfx:-}" || -z "${wineserver_bin:-}" ||
        ! -f "${wineserver_bin}" || -L "${wineserver_bin}" ]]; then
        return 2
    fi
    (
        export STEAM_COMPAT_DATA_PATH="${OBSERVER_PREFIX_DATA_PATH}"
        export WINEPREFIX="${OBSERVER_PREFIX_PATH}"
        "${wineserver_bin}" "${action}"
    ) >/dev/null 2>&1 &
    process_pid="$!"
    OBSERVER_WINESERVER_HELPER_PID="${process_pid}"
    starttime="$(observer_process_starttime "${process_pid}" || true)"
    if [[ "${starttime}" =~ ^[0-9]+$ ]]; then
        OBSERVER_WINESERVER_HELPER_STARTTIME="${starttime}"
        observer_prefix_verify_identity "${process_pid}" "${starttime}" ||
            verify_status=$?
        # A status-2 observation is only fatal if the process survives the
        # bounded wait; an already-exiting helper is safely reaped below.
    fi
    observer_wait_process_exit_bounded \
        "${process_pid}" "${OBSERVER_WINESERVER_GRACE_TICKS:-20}" || status=$?
    if [[ "${OBSERVER_WAIT_REAPED:-0}" != 1 ]]; then
        OBSERVER_WINESERVER_HELPER_TIMED_OUT=1
        if [[ "${verify_status}" == 2 ||
            ! "${OBSERVER_WINESERVER_HELPER_STARTTIME}" =~ ^[0-9]+$ ]]; then
            OBSERVER_WINESERVER_HELPER_IDENTITY_ERROR=1
        fi
        return 1
    fi
    OBSERVER_WINESERVER_HELPER_PID=""
    OBSERVER_WINESERVER_HELPER_STARTTIME=""
    if [[ "${status}" != 0 || "${OBSERVER_WAIT_STATUS:-125}" != 0 ]]; then
        return 1
    fi
    return 0
}

observer_signal_exact_prefix_identities()
{
    local signal="$1"
    local identity pid starttime signal_status
    if [[ "${signal}" != TERM && "${signal}" != KILL ]]; then
        return 2
    fi
    for identity in "${OBSERVER_PREFIX_IDENTITIES[@]}"; do
        read -r pid starttime <<<"${identity}"
        observer_prefix_signal_identity "${pid}" "${starttime}" "${signal}"
        signal_status=$?
        if [[ "${signal_status}" == 1 ]]; then
            continue
        fi
        if [[ "${signal_status}" != 0 ]]; then
            return 1
        fi
    done
    return 0
}

observer_wait_prefix_quiescence()
{
    local ticks="${1:-20}"
    local interval="${OBSERVER_CLEANUP_INTERVAL_SECONDS:-0.1}"
    if [[ ! "${ticks}" =~ ^[1-9][0-9]*$ ]]; then
        return 2
    fi
    for _ in $(seq 1 "${ticks}"); do
        if ! observer_prefix_scan; then
            return 1
        fi
        if [[ "${#OBSERVER_PREFIX_IDENTITIES[@]}" == 0 ]]; then
            return 0
        fi
        sleep "${interval}"
    done
    return 1
}

observer_cleanup_dedicated_prefix()
{
    local status=0
    OBSERVER_PREFIX_SCAN_ERROR=""
    if ! observer_prefix_scope_is_safe \
        "${runtime_root:-}" "${prefix_root:-}" "${prefix_pfx:-}"; then
        OBSERVER_PREFIX_SCAN_ERROR="dedicated prefix scope is not a validated directory"
        return 1
    fi
    if [[ "${OBSERVER_PREFIX_INITIALIZED:-1}" == 0 ]]; then
        if ! observer_prefix_scan; then
            return 1
        fi
        if [[ "${#OBSERVER_PREFIX_IDENTITIES[@]}" == 0 ]]; then
            return 0
        fi
        observer_signal_exact_prefix_identities TERM || return 1
        observer_wait_prefix_quiescence \
            "${OBSERVER_CLEANUP_TERM_GRACE_TICKS:-20}" || true
        observer_prefix_scan || return 1
        if [[ "${#OBSERVER_PREFIX_IDENTITIES[@]}" != 0 ]]; then
            observer_signal_exact_prefix_identities KILL || return 1
            observer_wait_prefix_quiescence \
                "${OBSERVER_CLEANUP_KILL_GRACE_TICKS:-20}" || true
        fi
        observer_prefix_scan || return 1
        [[ "${#OBSERVER_PREFIX_IDENTITIES[@]}" == 0 ]]
        return
    fi
    # A wineserver action's exit status is advisory: an already-idle prefix
    # may report nonzero even though the exact ownership scan is empty.  The
    # scanner, identity revalidation, pidfd signaling, and remaining-process
    # proof below are the authoritative cleanup result.  A timeout still
    # suppresses the second helper and delegates to the scanner.
    if [[ "${OBSERVER_TAGGED_HELPER_TIMED_OUT:-0}" == 1 ||
        "${OBSERVER_TAGGED_HELPER_IDENTITY_ERROR:-0}" == 1 ]]; then
        # A setup helper timeout/identity failure is already an evidence
        # failure. Do not start another wineserver helper; the exact scoped
        # scanner below is the only termination path for tracked children.
        status=1
    else
        observer_run_wineserver_action -k || true
        # Do not create a second helper after a timeout.  The exact-prefix
        # scanner below is the only permitted termination path for the tracked
        # helper and all other exact-prefix processes.
        if [[ "${OBSERVER_WINESERVER_HELPER_TIMED_OUT:-0}" != 1 &&
            "${OBSERVER_WINESERVER_HELPER_IDENTITY_ERROR:-0}" != 1 ]] &&
            ! observer_run_wineserver_action -w; then
            :
        fi
        if [[ "${OBSERVER_WINESERVER_HELPER_IDENTITY_ERROR:-0}" == 1 ]]; then
            status=1
        fi
    fi
    if ! observer_wait_prefix_quiescence \
        "${OBSERVER_WINESERVER_GRACE_TICKS:-20}"; then
        if [[ -n "${OBSERVER_PREFIX_SCAN_ERROR:-}" ]]; then
            return 1
        fi
        observer_signal_exact_prefix_identities TERM || return 1
        observer_wait_prefix_quiescence \
            "${OBSERVER_CLEANUP_TERM_GRACE_TICKS:-20}" || true
        if ! observer_prefix_scan; then
            return 1
        fi
        if [[ "${#OBSERVER_PREFIX_IDENTITIES[@]}" != 0 ]]; then
            observer_signal_exact_prefix_identities KILL || return 1
            observer_wait_prefix_quiescence \
                "${OBSERVER_CLEANUP_KILL_GRACE_TICKS:-20}" || true
        fi
    fi
    if ! observer_prefix_scan; then
        return 1
    fi
    if [[ "${#OBSERVER_PREFIX_IDENTITIES[@]}" != 0 ]]; then
        OBSERVER_PREFIX_SCAN_ERROR="exact dedicated-prefix processes remain"
        return 1
    fi
    return "${status}"
}

observer_finalize_tracked_process()
{
    local process_pid="$1"
    local expected_starttime="$2"
    local label="$3"
    local verify_status=0
    OBSERVER_TRACKED_PROCESS_FINALIZED=0
    if [[ -z "${process_pid}" ]]; then
        OBSERVER_TRACKED_PROCESS_FINALIZED=1
        return 0
    fi
    if observer_child_reaped_or_gone "${process_pid}"; then
        observer_reap_child_if_safe "${process_pid}" || return 1
        OBSERVER_TRACKED_PROCESS_FINALIZED=1
        return 0
    fi
    if [[ ! "${expected_starttime}" =~ ^[0-9]+$ ]]; then
        OBSERVER_PREFIX_SCAN_ERROR="${label} identity was not captured before cleanup"
        return 1
    fi
    observer_prefix_verify_identity \
        "${process_pid}" "${expected_starttime}" || verify_status=$?
    if observer_child_reaped_or_gone "${process_pid}"; then
        observer_reap_child_if_safe "${process_pid}" || return 1
        OBSERVER_TRACKED_PROCESS_FINALIZED=1
        return 0
    fi
    if [[ "${verify_status}" == 0 ]]; then
        OBSERVER_PREFIX_SCAN_ERROR="${label} remained after exact-prefix pidfd cleanup"
    elif [[ "${verify_status}" == 1 ]]; then
        OBSERVER_PREFIX_SCAN_ERROR="${label} PID identity changed before cleanup completed"
    else
        OBSERVER_PREFIX_SCAN_ERROR="${label} identity could not be revalidated"
    fi
    return 1
}

observer_runner_cleanup()
{
    local abnormal_exit="${1:-1}"
    local status=0
    if [[ "${OBSERVER_RUNNER_CLEANUP_DONE:-0}" == 1 ]]; then
        return "${OBSERVER_RUNNER_CLEANUP_STATUS:-1}"
    fi
    if [[ "${OBSERVER_RUNNER_CLEANUP_RUNNING:-0}" == 1 ]]; then
        return 1
    fi
    OBSERVER_RUNNER_CLEANUP_RUNNING=1
    if [[ -n "${external_capture_pid:-}" ]]; then
        observer_wait_and_escalate "${external_capture_pid}" 20 || true
        if [[ "${OBSERVER_WAIT_REAPED:-0}" != 1 ]]; then
            record_external_failure "observer remained active after bounded wait; exact-prefix pidfd cleanup was deferred"
        else
            external_capture_pid=""
        fi
    fi
    if [[ "${abnormal_exit}" == 1 ]]; then
        observer_cleanup_capture_transaction \
            "${capture_loaded_window:-0}" "${diagnose_process_ownership:-0}" \
            "${capture_directory:-}" "${external_capture_complete:-0}" \
            "${runner_final_success:-0}"
    fi
    if [[ -n "${launcher_pid:-}" ]]; then
        observer_wait_process_exit_bounded "${launcher_pid}" 20 || true
        if [[ "${OBSERVER_WAIT_REAPED:-0}" == 1 ]]; then
            launcher_pid=""
        fi
    fi
    if [[ -n "${runtime_root:-}" && -n "${prefix_root:-}" &&
        -n "${prefix_pfx:-}" ]]; then
        observer_cleanup_dedicated_prefix || status=1
    fi
    if [[ -n "${external_capture_pid:-}" ]]; then
        observer_finalize_tracked_process \
            "${external_capture_pid}" "${external_capture_starttime:-}" \
            "external observer" || status=1
        if [[ "${OBSERVER_TRACKED_PROCESS_FINALIZED:-0}" == 1 ]]; then
            external_capture_pid=""
        fi
    fi
    if [[ -n "${launcher_pid:-}" ]]; then
        observer_finalize_tracked_process \
            "${launcher_pid}" "${launcher_starttime:-}" launcher || status=1
        if [[ "${OBSERVER_TRACKED_PROCESS_FINALIZED:-0}" == 1 ]]; then
            launcher_pid=""
        fi
    fi
    if [[ -n "${OBSERVER_WINESERVER_HELPER_PID:-}" ]]; then
        observer_finalize_tracked_process \
            "${OBSERVER_WINESERVER_HELPER_PID}" \
            "${OBSERVER_WINESERVER_HELPER_STARTTIME:-}" \
            wineserver-helper || status=1
        if [[ "${OBSERVER_TRACKED_PROCESS_FINALIZED:-0}" == 1 ]]; then
            OBSERVER_WINESERVER_HELPER_PID=""
            OBSERVER_WINESERVER_HELPER_STARTTIME=""
        fi
    fi
    if [[ -n "${OBSERVER_TAGGED_HELPER_PID:-}" ]]; then
        observer_finalize_tracked_process \
            "${OBSERVER_TAGGED_HELPER_PID}" \
            "${OBSERVER_TAGGED_HELPER_STARTTIME:-}" \
            "${OBSERVER_TAGGED_HELPER_LABEL:-tagged-helper}" || status=1
        if [[ "${OBSERVER_TRACKED_PROCESS_FINALIZED:-0}" == 1 ]]; then
            OBSERVER_TAGGED_HELPER_PID=""
            OBSERVER_TAGGED_HELPER_STARTTIME=""
        fi
    fi
    OBSERVER_RUNNER_CLEANUP_STATUS="${status}"
    OBSERVER_RUNNER_CLEANUP_DONE=1
    OBSERVER_RUNNER_CLEANUP_RUNNING=0
    return "${status}"
}

observer_remove_runtime_root_after_cleanup()
{
    local root="${runtime_root:-}"
    if [[ "${OBSERVER_RUNNER_CLEANUP_DONE:-0}" != 1 ||
        "${OBSERVER_RUNNER_CLEANUP_STATUS:-1}" != 0 ||
        -z "${root}" || -L "${root}" || ! -d "${root}" ]]; then
        return 1
    fi
    if ! observer_prefix_scope_is_safe \
        "${root}" "${prefix_root:-}" "${prefix_pfx:-}" ||
        ! observer_prefix_scan ||
        [[ "${#OBSERVER_PREFIX_IDENTITIES[@]}" != 0 ]]; then
        OBSERVER_PREFIX_SCAN_ERROR="runtime root removal lacked exact zero-process proof"
        return 1
    fi
    cmake -E remove_directory "${root}" >/dev/null 2>&1 || return 1
    if [[ -e "${root}" || -L "${root}" ]]; then
        return 1
    fi
    return 0
}

observer_wait_and_escalate()
{
    local observer_pid="$1"
    local grace_iterations="${2:-20}"
    local status=124
    local reaped=0

    if [[ ! "${observer_pid}" =~ ^[1-9][0-9]*$ ||
        ! "${grace_iterations}" =~ ^[1-9][0-9]*$ ]]; then
        return 2
    fi
    # This helper is retained for callers, but is now strictly a bounded
    # read-only observation.  Exact termination is delegated to the scanner's
    # held-pidfd path after prefix ownership is revalidated.
    for _ in $(seq 1 "${grace_iterations}"); do
        if observer_child_reaped_or_gone "${observer_pid}"; then
            if observer_reap_child_if_safe "${observer_pid}"; then
                status="${OBSERVER_WAIT_STATUS:-0}"
                reaped=1
            else
                status=1
            fi
            break
        fi
        sleep 0.1
    done
    if [[ "${reaped}" == 0 ]] && observer_child_reaped_or_gone "${observer_pid}"; then
        if ! observer_reap_child_if_safe "${observer_pid}"; then
            status=1
        else
            status="${OBSERVER_WAIT_STATUS:-125}"
        fi
        reaped=1
    fi
    OBSERVER_WAIT_STATUS="${status}"
    OBSERVER_WAIT_ESCALATED=0
    OBSERVER_WAIT_REAPED="${reaped}"
    [[ "${reaped}" == 1 && "${status}" == 0 ]]
}
