#!/usr/bin/env bash

# Source-only helper for the runner's external observer. The caller must be
# the parent shell of the observer so wait(1) can reap the exact child PID.

# Raw cgroup variables are deliberately not trusted from the environment.
# Only observer_enable_cgroup_scope, called by the admission runner after its
# inner systemd validation, enables scoped enumeration.
OBSERVER_CGROUP_SCOPE_ENABLED=0
OBSERVER_CGROUP_TRUSTED_PID=""
OBSERVER_CGROUP_TRUSTED_STARTTIME=""
OBSERVER_CLEANUP_STAGE=""
OBSERVER_CLEANUP_REASON=""
OBSERVER_PREFIX_SIGNAL_FAILURE_REASON=""
OBSERVER_SENSITIVE_FDS=""
OBSERVER_PREFIX_SCAN_STATUS=""
OBSERVER_PREFIX_SCAN_DETAIL=""
OBSERVER_PREFIX_SCAN_OUTPUT_MAX_BYTES=65536
OBSERVER_TAGGED_HELPER_CAPTURE_MAX_BYTES=8192
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_FD=""
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_DEVICE=""
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_INODE=""
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_FD=""
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_DEVICE=""
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_INODE=""
OBSERVER_TAGGED_HELPER_CAPTURE_STDOUT_FD=""
OBSERVER_TAGGED_HELPER_CAPTURE_STDERR_FD=""
OBSERVER_TAGGED_HELPER_CAPTURE_STDOUT_NAME="prefix-initialization.stdout"
OBSERVER_TAGGED_HELPER_CAPTURE_STDERR_NAME="prefix-initialization.stderr"
OBSERVER_TAGGED_HELPER_DIAGNOSTIC_PENDING=0
OBSERVER_TAGGED_HELPER_DIAGNOSTIC_FINALIZED=0
OBSERVER_TAGGED_HELPER_DIAGNOSTIC_STATUS=0
OBSERVER_TAGGED_HELPER_DIAGNOSTIC_ERROR=""
OBSERVER_TAGGED_HELPER_EXIT_STATUS="null"
OBSERVER_TAGGED_HELPER_IDENTITY_STATUS="not-observed"
OBSERVER_TAGGED_HELPER_CAPTURE_HELPER=""

# F-284B may deliberately pass a retained source as /proc/self/fd/N.  This
# is an opt-in descriptor contract; ordinary v2-v7 callers continue to use
# their canonical project paths and the checks below remain unchanged for
# them.  The scalar identity is bound when the source is held and is checked
# again at every consumer boundary.
observer_f284b_held_fd_path_is_safe()
{
    local path="${1:-}" fd="${2:-}" identity="${3:-}" expected_size="${4:-}"
    local expected_sha="${5:-}" registered=0 registered_fd token token_fd token_identity
    local token_size token_sha actual_size actual_sha
    [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 &&
        "${fd}" =~ ^[0-9]+$ && "${fd}" -ge 3 && "${fd}" -le 1048575 &&
        "${path}" == "/proc/self/fd/${fd}" &&
        "${identity}" =~ ^[0-9]+:[0-9]+:[0-9]+:[0-9]+$ ]] || return 1
    for registered_fd in ${F284B_HELD_FDS:-}; do
        [[ "${registered_fd}" == "${fd}" ]] && registered=1
    done
    [[ "${registered}" == 1 ]] || return 1
    # The holder records size and digest beside the scalar dev/ino/uid/mode
    # identity.  Rechecking both catches in-place writes, which an inode-only
    # check cannot detect.  Legacy descriptor callers are rejected closed.
    for token in ${F284B_HELD_FD_META:-}; do
        IFS='|' read -r token_fd token_identity token_size token_sha <<<"${token}"
        if [[ "${token_fd}" == "${fd}" ]]; then
            [[ "${token_identity}" == "${identity}" ]] || return 1
            expected_size="${expected_size:-${token_size}}"
            expected_sha="${expected_sha:-${token_sha}}"
        fi
    done
    [[ "${expected_size}" =~ ^[1-9][0-9]*$ &&
        "${expected_sha}" =~ ^[0-9a-f]{64}$ ]] || return 1
    [[ "$(stat -Lc '%d:%i:%u:%a' -- "${path}" 2>/dev/null || true)" == "${identity}" ]] || return 1
    actual_size="$(stat -Lc '%s' -- "${path}" 2>/dev/null || true)"
    actual_sha="$(sha256sum -- "${path}" 2>/dev/null | awk '{print $1}')"
    [[ "${actual_size}" == "${expected_size}" && "${actual_sha}" == "${expected_sha}" ]]
}

observer_f284b_admit_source_path()
{
    local path="${1:-}" fd="${2:-}" identity="${3:-}"
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]]; then
        observer_f284b_held_fd_path_is_safe "${path}" "${fd}" "${identity}"
        return $?
    fi
    [[ -f "${path}" && ! -L "${path}" ]]
}

observer_register_sensitive_fd()
{
    local fd="$1"
    local existing count=0
    if [[ ! "${fd}" =~ ^[1-9][0-9]*$ || "${fd}" -lt 3 || "${fd}" -gt 1048575 ]]; then
        return 2
    fi
    for existing in ${OBSERVER_SENSITIVE_FDS:-}; do
        [[ "${existing}" == "${fd}" ]] && return 0
        (( count += 1 ))
    done
    if (( count >= 32 )); then
        return 2
    fi
    OBSERVER_SENSITIVE_FDS="${OBSERVER_SENSITIVE_FDS:+${OBSERVER_SENSITIVE_FDS} }${fd}"
    export OBSERVER_SENSITIVE_FDS
}

observer_close_sensitive_fds_in_child()
{
    observer_close_sensitive_fds_except ""
}

observer_close_sensitive_fds_except()
{
    local keep_fd="${1:-}" fd
    if [[ -n "${keep_fd}" &&
        ( ! "${keep_fd}" =~ ^[1-9][0-9]*$ || "${keep_fd}" -lt 3 ||
          "${keep_fd}" -gt 1048575 ) ]]; then
        return 2
    fi
    for fd in ${OBSERVER_SENSITIVE_FDS:-}; do
        if [[ ! "${fd}" =~ ^[1-9][0-9]*$ || "${fd}" -lt 3 || "${fd}" -gt 1048575 ]]; then
            return 2
        fi
        [[ -n "${keep_fd}" && "${fd}" == "${keep_fd}" ]] && continue
        # Closing with the write-direction form works for both read-only and
        # write-only descriptors; attempting both directions makes a valid
        # read-only FD look like a close failure on Bash.
        exec {fd}>&- 2>/dev/null || return 1
    done
    return 0
}

observer_close_sensitive_fds_except_many()
{
    local keep_fds="${1:-}" fd keep
    for fd in ${OBSERVER_SENSITIVE_FDS:-}; do
        if [[ ! "${fd}" =~ ^[1-9][0-9]*$ || "${fd}" -lt 3 ||
            "${fd}" -gt 1048575 ]]; then
            return 2
        fi
        keep=0
        for keep_fd in ${keep_fds}; do
            if [[ "${keep_fd}" == "${fd}" ]]; then
                keep=1
                break
            fi
        done
        [[ "${keep}" == 1 ]] && continue
        exec {fd}>&- 2>/dev/null || return 1
    done
    return 0
}

observer_exec_without_sensitive_fds()
{
    observer_close_sensitive_fds_in_child || exit 125
    exec "$@"
}

observer_exec_without_sensitive_fds_except()
{
    local keep_fd="$1"
    shift
    observer_close_sensitive_fds_except "${keep_fd}" || exit 125
    exec "$@"
}

observer_exec_without_sensitive_fds_except_many()
{
    local keep_fds="$1"
    shift
    observer_close_sensitive_fds_except_many "${keep_fds}" || exit 125
    exec "$@"
}

observer_record_cleanup_failure()
{
    local stage="$1"
    local reason="$2"
    if [[ -z "${OBSERVER_CLEANUP_STAGE:-}" ]]; then
        OBSERVER_CLEANUP_STAGE="${stage}"
        OBSERVER_CLEANUP_REASON="${reason}"
    fi
}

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
    local capture_directory="${OBSERVER_CAPTURE_DIRECTORY_DESCRIPTOR:-$3}"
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
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]]; then
        local fd="${F284B_PREFIX_SCANNER_FD:-}"
        local identity="${F284B_PREFIX_SCANNER_IDENTITY:-}"
        local held="/proc/self/fd/${fd}"
        observer_f284b_held_fd_path_is_safe "${held}" "${fd}" "${identity}" || return 1
        printf '%s\n' "${held}"
        return 0
    fi
    if [[ -n "${OBSERVER_PREFIX_SCAN_TOOL:-}" ]]; then
        printf '%s\n' "${OBSERVER_PREFIX_SCAN_TOOL}"
        return 0
    fi
    local helper_directory
    helper_directory="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
    printf '%s\n' "${helper_directory}/observer-prefix-process-scan.py"
}

observer_cleanup_prefix_scan_capture_tool()
{
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]]; then
        local fd="${F284B_PREFIX_SCAN_CAPTURE_FD:-}"
        local identity="${F284B_PREFIX_SCAN_CAPTURE_IDENTITY:-}"
        local held="/proc/self/fd/${fd}"
        observer_f284b_held_fd_path_is_safe "${held}" "${fd}" "${identity}" || return 1
        printf '%s\n' "${held}"
        return 0
    fi
    if [[ -n "${OBSERVER_PREFIX_SCAN_CAPTURE_TOOL:-}" ]]; then
        printf '%s\n' "${OBSERVER_PREFIX_SCAN_CAPTURE_TOOL}"
        return 0
    fi
    local helper_directory
    helper_directory="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
    printf '%s\n' "${helper_directory}/../tools/capture_observer_prefix_scan.py"
}

observer_reap_tracked_child_before_scan()
{
    local pid_name="$1"
    local starttime_name="$2"
    local pid starttime current
    pid="${!pid_name:-}"
    starttime="${!starttime_name:-}"
    [[ -z "${pid}" ]] && return 0
    if [[ ! "${pid}" =~ ^[1-9][0-9]*$ ||
        ! "${starttime}" =~ ^[0-9]+$ ]]; then
        return 2
    fi
    # A gone/zombie direct child is the only case in which this helper waits.
    # Live children are left for the exact-prefix scanner; an identity change
    # is a hard failure and never receives a numeric signal here.
    if observer_child_reaped_or_gone "${pid}"; then
        # Keep the captured identity attached to the safe-reap boundary. A
        # zombie still has /proc metadata, so reject a changed starttime (and
        # a non-child parent) before wait; a genuinely gone direct child is
        # proved by the wait boundary itself.
        if [[ -r "/proc/${pid}/stat" ]]; then
            current="$(observer_process_starttime "${pid}" || true)"
            if [[ ! "${current}" =~ ^[0-9]+$ || "${current}" != "${starttime}" ]]; then
                return 2
            fi
            if [[ -r "/proc/${pid}/status" &&
                "$(awk '/^PPid:/ { print $2; exit }' "/proc/${pid}/status" 2>/dev/null || true)" != "$$" ]]; then
                return 2
            fi
        fi
        observer_reap_child_if_safe "${pid}" "${starttime}" || return 2
        printf -v "${pid_name}" '%s' ''
        printf -v "${starttime_name}" '%s' ''
        return 0
    fi
    current="$(observer_process_starttime "${pid}" || true)"
    if [[ ! "${current}" =~ ^[0-9]+$ || "${current}" != "${starttime}" ]]; then
        return 2
    fi
    return 0
}

observer_reap_tracked_children_before_scan()
{
    local status=0
    observer_reap_tracked_child_before_scan launcher_pid launcher_starttime || status=1
    observer_reap_tracked_child_before_scan external_capture_pid \
        external_capture_starttime || status=1
    observer_reap_tracked_child_before_scan OBSERVER_WINESERVER_HELPER_PID \
        OBSERVER_WINESERVER_HELPER_STARTTIME || status=1
    observer_reap_tracked_child_before_scan OBSERVER_TAGGED_HELPER_PID \
        OBSERVER_TAGGED_HELPER_STARTTIME || status=1
    return "${status}"
}

observer_prefix_scope_is_safe()
{
    local runtime_root_value="$1"
    local data_path="$2"
    local prefix_path="$3"
    local runtime_canonical data_canonical prefix_canonical
    if [[ "${OBSERVER_DESCRIPTOR_BOUND_ROOTS:-0}" == 1 ]]; then
        runtime_root_value="${OBSERVER_DESCRIPTOR_RUNTIME_ROOT:-}"
        data_path="${OBSERVER_DESCRIPTOR_DATA_PATH:-}"
        prefix_path="${OBSERVER_DESCRIPTOR_PREFIX_PATH:-}"
    fi
    if [[ -z "${runtime_root_value}" || -z "${data_path}" ||
        -z "${prefix_path}" || ! -d "${runtime_root_value}" ]]; then
        return 1
    fi
    if [[ "${OBSERVER_DESCRIPTOR_BOUND_ROOTS:-0}" != 1 &&
        ( -L "${runtime_root_value}" || -L "${data_path}" ||
          -L "${prefix_path}" ) ]]; then
        return 1
    fi
    if [[ "${OBSERVER_DESCRIPTOR_BOUND_ROOTS:-0}" == 1 ]]; then
        # v7 passes supervisor-owned /proc/<pid>/fd/<fd>/... paths so the
        # scanner and cleanup helpers cannot be retargeted by replacing the
        # public runtime leaf.  This is opt-in; frozen runners retain the
        # historical canonical-path contract below.
        local descriptor_pid="${OBSERVER_DESCRIPTOR_SUPERVISOR_PID:-}"
        local descriptor_root="${OBSERVER_DESCRIPTOR_RUNTIME_ROOT:-}"
        local descriptor_data="${OBSERVER_DESCRIPTOR_DATA_PATH:-}"
        local descriptor_prefix="${OBSERVER_DESCRIPTOR_PREFIX_PATH:-}"
        local descriptor_fd="${OBSERVER_DESCRIPTOR_RUNTIME_FD:-}"
        local descriptor_device="${OBSERVER_DESCRIPTOR_RUNTIME_DEVICE:-}"
        local descriptor_inode="${OBSERVER_DESCRIPTOR_RUNTIME_INODE:-}"
        if [[ ! "${descriptor_pid}" =~ ^[1-9][0-9]*$ ||
            ! "${descriptor_fd}" =~ ^[1-9][0-9]*$ || "${descriptor_fd}" -lt 3 ||
            ! "${descriptor_device}" =~ ^[0-9]+$ ||
            ! "${descriptor_inode}" =~ ^[1-9][0-9]*$ ||
            "${runtime_root_value}" != "${descriptor_root}" ||
            "${data_path}" != "${descriptor_data}" ||
            "${prefix_path}" != "${descriptor_prefix}" ||
            ! -d "${runtime_root_value}" || ! -d "${data_path}" ||
            ! -d "${prefix_path}" ||
            "$(stat -Lc '%d:%i' -- "/proc/${descriptor_pid}/fd/${descriptor_fd}" 2>/dev/null || true)" != "${descriptor_device}:${descriptor_inode}" ]]; then
            return 1
        fi
        runtime_canonical="$(realpath -e -- "${runtime_root_value}" 2>/dev/null || true)"
        data_canonical="$(realpath -e -- "${data_path}" 2>/dev/null || true)"
        prefix_canonical="$(realpath -e -- "${prefix_path}" 2>/dev/null || true)"
    else
        runtime_canonical="$(realpath -e -- "${runtime_root_value}" 2>/dev/null || true)"
        data_canonical="$(realpath -m -- "${data_path}" 2>/dev/null || true)"
        prefix_canonical="$(realpath -m -- "${prefix_path}" 2>/dev/null || true)"
    fi
    if [[ -z "${runtime_canonical}" || -z "${data_canonical}" ||
        -z "${prefix_canonical}" ||
        "${data_canonical}" != "${runtime_canonical}/"* ||
        "${prefix_canonical}" != "${data_canonical}/"* ]]; then
        return 1
    fi
    if [[ "${OBSERVER_DESCRIPTOR_BOUND_ROOTS:-0}" == 1 ]]; then
        OBSERVER_PREFIX_RUNTIME_ROOT="${runtime_root_value}"
        OBSERVER_PREFIX_DATA_PATH="${data_path}"
        OBSERVER_PREFIX_PATH="${prefix_path}"
    else
        OBSERVER_PREFIX_RUNTIME_ROOT="${runtime_canonical}"
        OBSERVER_PREFIX_DATA_PATH="${data_canonical}"
        OBSERVER_PREFIX_PATH="${prefix_canonical}"
    fi
    return 0
}

observer_prefix_scan()
{
    local output status=0 output_limit helper_protocol helper_status
    local helper_fd helper_source_fd helper_pid helper_protocol_byte helper_protocol_extra
    local helper_protocol_bytes helper_protocol_limit helper_protocol_newline
    local helper_protocol_framing helper_error_size helper_error_size_value
    local helper_error_hex helper_error_hex_length helper_error_escaped helper_error
    local helper_error_pair helper_error_valid helper_index
    local scanner capture_tool proc_root uid_value escaped_output
    local scan_status scan_status_value overflow output_size output_size_value
    local output_limit_value
    local escaped_output_length
    local error_pattern success_pattern identity_pattern
    local runtime_directory_fd runtime_directory_device runtime_directory_inode
    local capture_args=()
    local -a cgroup_args=()
    OBSERVER_PREFIX_SCAN_STATUS=""
    OBSERVER_PREFIX_SCAN_DETAIL=""
    output_limit="${OBSERVER_PREFIX_SCAN_OUTPUT_MAX_BYTES:-65536}"
    # Validate the decimal width before arithmetic.  In particular, an
    # attacker-controlled environment value must not overflow Bash's integer
    # arithmetic when limit+1 is computed below.
    if [[ ! "${output_limit}" =~ ^[1-9][0-9]*$ ]] ||
        (( ${#output_limit} > 5 )) ||
        ( (( ${#output_limit} == 5 )) && [[ "${output_limit}" > 65536 ]] ); then
        OBSERVER_PREFIX_SCAN_STATUS=2
        OBSERVER_PREFIX_SCAN_DETAIL="scanner output limit is invalid"
        OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 2
    fi
    output_limit_value=$((10#${output_limit}))
    # The helper protocol expands each captured byte to four ASCII bytes and
    # adds a bounded fixed header.  This is only a framing bound; the helper
    # still enforces the scanner output cap independently.
    helper_protocol_limit=$((4 * (output_limit_value + 1) + 128))
    if ! observer_reap_tracked_children_before_scan; then
        OBSERVER_PREFIX_SCAN_STATUS=2
        OBSERVER_PREFIX_SCAN_DETAIL="tracked child identity could not be safely reaped"
        OBSERVER_PREFIX_SCAN_ERROR="tracked child identity could not be safely reaped"
        observer_record_cleanup_failure cleanup-tracked-finalization tracked-process-finalization
        return 1
    fi
    scanner="$(observer_cleanup_prefix_scan_tool)"
    capture_tool="$(observer_cleanup_prefix_scan_capture_tool)"
    proc_root="${OBSERVER_PROC_ROOT:-/proc}"
    uid_value="${OBSERVER_CURRENT_UID:-$(id -u)}"
    if [[ ! "${uid_value}" =~ ^[0-9]+$ || ! "${proc_root}" = /* ||
        ( "${F284B_DESCRIPTOR_MODE:-0}" != 1 &&
          ( ! -f "${scanner}" || -L "${scanner}" ||
            ! -f "${capture_tool}" || -L "${capture_tool}" ) ) ]]; then
        OBSERVER_PREFIX_SCAN_STATUS=2
        OBSERVER_PREFIX_SCAN_DETAIL="scanner inputs are invalid"
        OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 2
    fi
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]] && {
        ! observer_f284b_held_fd_path_is_safe "${scanner}" "${F284B_PREFIX_SCANNER_FD:-}" "${F284B_PREFIX_SCANNER_IDENTITY:-}" ||
        ! observer_f284b_held_fd_path_is_safe "${capture_tool}" "${F284B_PREFIX_SCAN_CAPTURE_FD:-}" "${F284B_PREFIX_SCAN_CAPTURE_IDENTITY:-}";
    }; then
        OBSERVER_PREFIX_SCAN_STATUS=2
        OBSERVER_PREFIX_SCAN_DETAIL="scanner inputs are invalid"
        OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 2
    fi
    if [[ "${OBSERVER_CGROUP_SCOPE_ENABLED:-0}" == 1 ]]; then
        if [[ ! "${OBSERVER_CGROUP_DIR_FD:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_DEVICE:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_INODE:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_TRUSTED_PID:-}" =~ ^[1-9][0-9]*$ ||
            ! "${OBSERVER_CGROUP_TRUSTED_STARTTIME:-}" =~ ^[0-9]+$ ]]; then
            OBSERVER_PREFIX_SCAN_STATUS=2
            OBSERVER_PREFIX_SCAN_DETAIL="incomplete held cgroup identity"
            OBSERVER_PREFIX_SCAN_ERROR="incomplete held cgroup identity"
            observer_record_cleanup_failure cleanup-prefix-scan scan-failed
            return 2
        fi
        cgroup_args=(--cgroup-fd "${OBSERVER_CGROUP_DIR_FD}"
            --cgroup-device "${OBSERVER_CGROUP_DEVICE}"
            --cgroup-inode "${OBSERVER_CGROUP_INODE}"
            --trusted-pid "${OBSERVER_CGROUP_TRUSTED_PID}"
            --trusted-starttime "${OBSERVER_CGROUP_TRUSTED_STARTTIME}")
    fi
    runtime_directory_fd="${OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD:-}"
    runtime_directory_device="${OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE:-}"
    runtime_directory_inode="${OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE:-}"
    if [[ ! "${runtime_directory_fd}" =~ ^[0-9]+$ ||
        ! "${runtime_directory_device}" =~ ^[0-9]+$ ||
        ! "${runtime_directory_inode}" =~ ^[0-9]+$ ]]; then
        OBSERVER_PREFIX_SCAN_STATUS=2
        OBSERVER_PREFIX_SCAN_DETAIL="descriptor-bound runtime directory identity is missing"
        OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 2
    fi
    if (( runtime_directory_fd < 3 )); then
        OBSERVER_PREFIX_SCAN_STATUS=2
        OBSERVER_PREFIX_SCAN_DETAIL="descriptor-bound runtime directory identity is missing"
        OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 2
    fi
    capture_args=(
        --runtime-fd "${runtime_directory_fd}"
        --runtime-device "${runtime_directory_device}"
        --runtime-inode "${runtime_directory_inode}"
        --limit "${output_limit}"
        --scanner "${scanner}"
        --proc-root "${proc_root}"
        --uid "${uid_value}"
        --runtime-root "${OBSERVER_PREFIX_RUNTIME_ROOT}"
        --data-path "${OBSERVER_PREFIX_DATA_PATH}"
        --prefix-path "${OBSERVER_PREFIX_PATH}"
    )
    if ((${#cgroup_args[@]})); then
        capture_args+=("${cgroup_args[@]}")
    fi
    # Keep the helper's framing bytes intact.  Command substitution removes
    # trailing newlines and cannot distinguish a valid record from an extra
    # blank record.  `exec` makes Python the direct child of this shell's
    # coprocess; the helper itself remains the direct parent of the scanner.
    unset OBSERVER_PREFIX_SCAN_HELPER OBSERVER_PREFIX_SCAN_HELPER_PID || true
    coproc OBSERVER_PREFIX_SCAN_HELPER {
        exec python3 "${capture_tool}" "${capture_args[@]}" 2>/dev/null
    }
    helper_source_fd="${OBSERVER_PREFIX_SCAN_HELPER[0]}"
    helper_pid="${OBSERVER_PREFIX_SCAN_HELPER_PID}"
    # Bash may close the array-owned coprocess descriptor as soon as it
    # observes child exit. Duplicate it immediately so unread final bytes
    # (especially the required newline) remain available to this function.
    if ! exec {helper_fd}<&"${helper_source_fd}"; then
        wait "${helper_pid}" || true
        OBSERVER_PREFIX_SCAN_STATUS=2
        OBSERVER_PREFIX_SCAN_DETAIL="descriptor-bound scanner capture failed"
        OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 2
    fi
    helper_protocol=""
    helper_protocol_bytes=0
    helper_protocol_newline=0
    while (( helper_protocol_bytes < helper_protocol_limit )); do
        helper_protocol_byte=""
        if LC_ALL=C IFS= read -r -N 1 -u "${helper_fd}" helper_protocol_byte; then
            (( helper_protocol_bytes += 1 ))
            if [[ "${helper_protocol_byte}" == $'\n' ]]; then
                helper_protocol_newline=1
                break
            fi
            helper_protocol+="${helper_protocol_byte}"
        else
            break
        fi
    done
    if (( helper_protocol_newline == 1 )); then
        # A second bounded read is required: it rejects an extra newline,
        # trailing record, or any other bytes after the first record.
        helper_protocol_extra=""
        if LC_ALL=C IFS= read -r -N 1 -u "${helper_fd}" helper_protocol_extra; then
            helper_protocol_framing=0
        else
            helper_protocol_framing=1
        fi
    else
        helper_protocol_framing=0
    fi
    exec {helper_fd}<&- 2>/dev/null || true
    if wait "${helper_pid}"; then
        helper_status=0
    else
        helper_status=$?
    fi
    if (( helper_protocol_framing != 1 )); then
        OBSERVER_PREFIX_SCAN_STATUS=2
        OBSERVER_PREFIX_SCAN_DETAIL="descriptor-bound scanner capture failed"
        OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 2
    fi
    if [[ "${helper_status}" != 0 ]]; then
        error_pattern='^error_size=([0-9]+) error_payload=([0-9a-f]+)$'
        if [[ "${helper_status}" == 2 &&
            "${helper_protocol}" =~ ${error_pattern} ]]; then
            helper_error_size="${BASH_REMATCH[1]}"
            helper_error_hex="${BASH_REMATCH[2]}"
            helper_error_hex_length=${#helper_error_hex}
            if [[ ! "${helper_error_size}" =~ ^(0|[1-9][0-9]*)$ ||
                "${helper_error_size}" == 0 ||
                ${#helper_error_size} -gt 3 ||
                ! "${helper_error_hex}" =~ ^[0-9a-f]+$ ||
                ${helper_error_hex_length} -eq 0 ||
                $((helper_error_hex_length % 2)) -ne 0 ]]; then
                OBSERVER_PREFIX_SCAN_STATUS=2
                OBSERVER_PREFIX_SCAN_DETAIL="descriptor-bound scanner capture failed"
                OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
                observer_record_cleanup_failure cleanup-prefix-scan scan-failed
                return 2
            fi
            helper_error_size_value=$((10#${helper_error_size}))
            if (( helper_error_size_value > 512 )) ||
                (( helper_error_size_value != helper_error_hex_length / 2 )); then
                OBSERVER_PREFIX_SCAN_STATUS=2
                OBSERVER_PREFIX_SCAN_DETAIL="descriptor-bound scanner capture failed"
                OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
                observer_record_cleanup_failure cleanup-prefix-scan scan-failed
                return 2
            fi
            # The payload is canonical ASCII, with only tab/LF/CR controls
            # allowed. NUL, other controls, and non-ASCII bytes are rejected
            # before any shell decoding.
            helper_error_valid=1
            for ((helper_index=0; helper_index<helper_error_hex_length; helper_index+=2)); do
                helper_error_pair="${helper_error_hex:helper_index:2}"
                case "${helper_error_pair}" in
                    09|0a|0d|2[0-9a-f]|3[0-9a-f]|4[0-9a-f]|5[0-9a-f]|6[0-9a-f]|7[0-9a-e]) ;;
                    *) helper_error_valid=0; break ;;
                esac
            done
            if (( helper_error_valid != 1 )); then
                OBSERVER_PREFIX_SCAN_STATUS=2
                OBSERVER_PREFIX_SCAN_DETAIL="descriptor-bound scanner capture failed"
                OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
                observer_record_cleanup_failure cleanup-prefix-scan scan-failed
                return 2
            fi
            helper_error_escaped=""
            for ((helper_index=0; helper_index<helper_error_hex_length; helper_index+=2)); do
                helper_error_escaped+="\\x${helper_error_hex:helper_index:2}"
            done
            if ! printf -v helper_error '%b' "${helper_error_escaped}"; then
                OBSERVER_PREFIX_SCAN_STATUS=2
                OBSERVER_PREFIX_SCAN_DETAIL="descriptor-bound scanner capture failed"
                OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
                observer_record_cleanup_failure cleanup-prefix-scan scan-failed
                return 2
            fi
            OBSERVER_PREFIX_SCAN_STATUS=2
            OBSERVER_PREFIX_SCAN_DETAIL="descriptor-bound scanner capture refused: ${helper_error}"
            OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
            observer_record_cleanup_failure cleanup-prefix-scan scan-failed
            return 2
        fi
        OBSERVER_PREFIX_SCAN_STATUS=2
        OBSERVER_PREFIX_SCAN_DETAIL="descriptor-bound scanner capture failed"
        OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 2
    fi
    success_pattern='^status=([0-9]+) overflow=([01]) size=([0-9]+) payload=(.*)$'
    if [[ ! "${helper_protocol}" =~ ${success_pattern} ]]; then
        OBSERVER_PREFIX_SCAN_STATUS=2
        OBSERVER_PREFIX_SCAN_DETAIL="descriptor-bound scanner capture failed"
        OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 2
    fi
    scan_status="${BASH_REMATCH[1]}"
    overflow="${BASH_REMATCH[2]}"
    output_size="${BASH_REMATCH[3]}"
    escaped_output="${BASH_REMATCH[4]}"
    escaped_output_length=${#escaped_output}
    if [[ ! "${scan_status}" =~ ^(0|[1-9][0-9]*)$ ||
        ! "${output_size}" =~ ^(0|[1-9][0-9]*)$ ||
        ${#scan_status} -gt 3 || ${#output_size} -gt 5 ||
        ! "${escaped_output}" =~ ^(\\x[0-9a-f]{2})*$ ||
        $((escaped_output_length % 4)) -ne 0 ]]; then
        OBSERVER_PREFIX_SCAN_STATUS=2
        OBSERVER_PREFIX_SCAN_DETAIL="descriptor-bound scanner protocol was invalid"
        OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 2
    fi
    scan_status_value=$((10#${scan_status}))
    output_size_value=$((10#${output_size}))
    if (( scan_status_value > 255 ||
        output_size_value != escaped_output_length / 4 ||
        output_size_value > output_limit_value + 1 )); then
        OBSERVER_PREFIX_SCAN_STATUS=2
        OBSERVER_PREFIX_SCAN_DETAIL="descriptor-bound scanner protocol was invalid"
        OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 2
    fi
    if [[ "${overflow}" == 1 ]]; then
        OBSERVER_PREFIX_SCAN_STATUS=125
        OBSERVER_PREFIX_SCAN_DETAIL="scanner output exceeded bounded output limit"
        OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 1
    fi
    # Decode only the helper's fixed hex protocol in Bash.  This avoids a
    # second pathname/FD-sensitive decoder process and preserves all trailing
    # newlines in the scanner payload.
    if ! printf -v output '%b' "${escaped_output}"; then
        OBSERVER_PREFIX_SCAN_STATUS=2
        OBSERVER_PREFIX_SCAN_DETAIL="descriptor-bound scanner payload could not be decoded"
        OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SCAN_DETAIL}"
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 2
    fi
    status="${scan_status_value}"
    OBSERVER_PREFIX_SCAN_STATUS="${status}"
    OBSERVER_PREFIX_SCAN_DETAIL="${output}"
    if [[ "${status}" != 0 ]]; then
        OBSERVER_PREFIX_SCAN_ERROR="${output}"
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 1
    fi
    OBSERVER_PREFIX_IDENTITIES=()
    identity_pattern='^[1-9][0-9]* [0-9]+$'
    while IFS= read -r identity; do
        [[ -z "${identity}" ]] && continue
        if [[ ! "${identity}" =~ ${identity_pattern} ]]; then
            OBSERVER_PREFIX_SCAN_STATUS=2
            OBSERVER_PREFIX_SCAN_DETAIL="scanner emitted malformed identity"
            OBSERVER_PREFIX_SCAN_ERROR="scanner emitted malformed identity"
            observer_record_cleanup_failure cleanup-prefix-scan scan-failed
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
    OBSERVER_PREFIX_SIGNAL_FAILURE_REASON=""
    if [[ ! "${pid}" =~ ^[1-9][0-9]*$ ||
        ! "${starttime}" =~ ^[0-9]+$ ||
        "${signal_name}" != TERM && "${signal_name}" != KILL ]]; then
        OBSERVER_PREFIX_SIGNAL_FAILURE_REASON="signal-protocol-refused"
        return 2
    fi
    scanner="$(observer_cleanup_prefix_scan_tool)"
    proc_root="${OBSERVER_PROC_ROOT:-/proc}"
    uid_value="${OBSERVER_CURRENT_UID:-$(id -u)}"
    if [[ -z "${scanner}" ||
        ( "${F284B_DESCRIPTOR_MODE:-0}" != 1 && ( ! -f "${scanner}" || -L "${scanner}" ) ) ||
        ! "${proc_root}" = /* || ! "${uid_value}" =~ ^[0-9]+$ ]]; then
        OBSERVER_PREFIX_SIGNAL_FAILURE_REASON="signal-protocol-refused"
        return 2
    fi
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]] &&
        ! observer_f284b_held_fd_path_is_safe "${scanner}" "${F284B_PREFIX_SCANNER_FD:-}" "${F284B_PREFIX_SCANNER_IDENTITY:-}"; then
        OBSERVER_PREFIX_SIGNAL_FAILURE_REASON="signal-protocol-refused"
        return 2
    fi
    if [[ "${OBSERVER_CGROUP_SCOPE_ENABLED:-0}" == 1 ]]; then
        if [[ ! "${OBSERVER_CGROUP_DIR_FD:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_DEVICE:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_INODE:-}" =~ ^[0-9]+$ ||
            ! "${OBSERVER_CGROUP_TRUSTED_PID:-}" =~ ^[1-9][0-9]*$ ||
            ! "${OBSERVER_CGROUP_TRUSTED_STARTTIME:-}" =~ ^[0-9]+$ ]]; then
            OBSERVER_PREFIX_SIGNAL_FAILURE_REASON="signal-protocol-refused"
            OBSERVER_PREFIX_SCAN_ERROR="signal-protocol-refused"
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
    case "${output}" in
        signal-cgroup-refused)
            OBSERVER_PREFIX_SIGNAL_FAILURE_REASON="signal-cgroup-refused" ;;
        signal-pidfd-open-refused)
            OBSERVER_PREFIX_SIGNAL_FAILURE_REASON="signal-pidfd-open-refused" ;;
        signal-pidfd-send-refused)
            OBSERVER_PREFIX_SIGNAL_FAILURE_REASON="signal-pidfd-send-refused" ;;
        signal-pidfd-close-refused)
            OBSERVER_PREFIX_SIGNAL_FAILURE_REASON="signal-pidfd-close-refused" ;;
        signal-identity-refused)
            OBSERVER_PREFIX_SIGNAL_FAILURE_REASON="signal-identity-refused" ;;
        signal-protocol-refused)
            OBSERVER_PREFIX_SIGNAL_FAILURE_REASON="signal-protocol-refused" ;;
        *)
            OBSERVER_PREFIX_SIGNAL_FAILURE_REASON="signal-protocol-refused" ;;
    esac
    # Never retain scanner stderr here: it may contain a PID, path, or private
    # process metadata. Cleanup evidence receives only the closed token.
    OBSERVER_PREFIX_SCAN_ERROR="${OBSERVER_PREFIX_SIGNAL_FAILURE_REASON}"
    return 2
}

observer_record_prefix_signal_failure()
{
    local reason="${OBSERVER_PREFIX_SIGNAL_FAILURE_REASON:-signal-protocol-refused}"
    case "${reason}" in
        signal-cgroup-refused|signal-pidfd-open-refused|signal-pidfd-send-refused|\
        signal-pidfd-close-refused|signal-identity-refused|signal-protocol-refused|\
        signal-failed) ;;
        *) reason="signal-protocol-refused" ;;
    esac
    observer_record_cleanup_failure cleanup-signal "${reason}"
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
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]] &&
        ! observer_f284b_held_fd_path_is_safe "${scanner}" "${F284B_PREFIX_SCANNER_FD:-}" "${F284B_PREFIX_SCANNER_IDENTITY:-}"; then
        OBSERVER_PREFIX_SCAN_ERROR="signal-protocol-refused"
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
    helper="${OBSERVER_CGROUP_SCOPE_PY:-${helper_directory}/observer-cgroup-scope.py}"
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]] &&
        ! observer_f284b_held_fd_path_is_safe "${helper}" \
            "${F284B_CGROUP_SCOPE_PY_FD:-}" "${F284B_CGROUP_SCOPE_PY_IDENTITY:-}"; then
        return 1
    fi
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
    local expected_starttime="${2:-}"
    local current_starttime
    local status=0
    if ! observer_child_reaped_or_gone "${child_pid}"; then
        return 1
    fi
    if [[ -n "${expected_starttime}" && -r "/proc/${child_pid}/stat" ]]; then
        current_starttime="$(observer_process_starttime "${child_pid}" || true)"
        if [[ ! "${current_starttime}" =~ ^[0-9]+$ ||
            "${current_starttime}" != "${expected_starttime}" ]]; then
            return 1
        fi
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
    OBSERVER_TAGGED_HELPER_EXIT_STATUS="null"
    OBSERVER_TAGGED_HELPER_IDENTITY_STATUS="not-observed"
    OBSERVER_TAGGED_HELPER_PID="${process_pid}"
    OBSERVER_TAGGED_HELPER_STARTTIME="$(observer_process_starttime "${process_pid}" || true)"
    if [[ ! "${OBSERVER_TAGGED_HELPER_STARTTIME}" =~ ^[0-9]+$ ]]; then
        OBSERVER_TAGGED_HELPER_IDENTITY_ERROR=1
        OBSERVER_TAGGED_HELPER_IDENTITY_STATUS="identity-error"
    else
        OBSERVER_TAGGED_HELPER_IDENTITY_ERROR=0
        observer_prefix_verify_identity \
            "${process_pid}" "${OBSERVER_TAGGED_HELPER_STARTTIME}" || verify_status=$?
        if [[ "${verify_status}" == 2 ]]; then
            OBSERVER_TAGGED_HELPER_IDENTITY_ERROR=1
            OBSERVER_TAGGED_HELPER_IDENTITY_STATUS="identity-error"
        elif [[ "${verify_status}" == 1 ]]; then
            OBSERVER_TAGGED_HELPER_IDENTITY_ERROR=1
            OBSERVER_TAGGED_HELPER_IDENTITY_STATUS="exited-before-identity"
        else
            OBSERVER_TAGGED_HELPER_IDENTITY_STATUS="verified"
        fi
    fi
    observer_wait_process_exit_bounded "${process_pid}" "${grace_ticks}" || status=$?
    if [[ "${OBSERVER_WAIT_REAPED:-0}" != 1 ]]; then
        OBSERVER_TAGGED_HELPER_TIMED_OUT=1
        OBSERVER_TAGGED_HELPER_IDENTITY_STATUS="${OBSERVER_TAGGED_HELPER_IDENTITY_STATUS:-not-observed}"
        OBSERVER_PREFIX_SCAN_ERROR="${label} exceeded its bounded lifetime"
        return 1
    fi
    OBSERVER_TAGGED_HELPER_EXIT_STATUS="${OBSERVER_WAIT_STATUS:-125}"
    OBSERVER_TAGGED_HELPER_PID=""
    OBSERVER_TAGGED_HELPER_STARTTIME=""
    [[ "${status}" == 0 && "${OBSERVER_WAIT_STATUS:-125}" == 0 ]]
}

observer_prepare_tagged_helper_capture()
{
    local runtime_fd="${OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_FD:-}"
    local runtime_device="${OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_DEVICE:-}"
    local runtime_inode="${OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_INODE:-}"
    local capture_fd="${OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_FD:-}"
    local capture_device="${OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_DEVICE:-}"
    local capture_inode="${OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_INODE:-}"
    local stdout_path stderr_path stdout_device stdout_inode stderr_device stderr_inode
    if [[ ! "${runtime_fd}" =~ ^[1-9][0-9]*$ || "${runtime_fd}" -lt 3 ||
        ! "${runtime_device}" =~ ^[0-9]+$ ||
        ! "${runtime_inode}" =~ ^[1-9][0-9]*$ ||
        ! "${capture_fd}" =~ ^[1-9][0-9]*$ || "${capture_fd}" -lt 3 ||
        ! "${capture_device}" =~ ^[0-9]+$ ||
        ! "${capture_inode}" =~ ^[1-9][0-9]*$ ]]; then
        return 2
    fi
    if ! stat -Lc '%F %d %i' "/proc/self/fd/${runtime_fd}" 2>/dev/null |
        grep -q "^directory ${runtime_device} ${runtime_inode}$" ||
        ! stat -Lc '%F %d %i' "/proc/self/fd/${capture_fd}" 2>/dev/null |
        grep -q "^directory ${capture_device} ${capture_inode}$"; then
        return 2
    fi
    stdout_path="/proc/self/fd/${runtime_fd}/${OBSERVER_TAGGED_HELPER_CAPTURE_STDOUT_NAME}"
    stderr_path="/proc/self/fd/${runtime_fd}/${OBSERVER_TAGGED_HELPER_CAPTURE_STDERR_NAME}"
    # `noclobber` makes these fresh-run output files exclusive.  The held
    # runtime descriptor, followed by an FD stat, prevents a pathname swap
    # from changing the output object after creation.
    set -C
    exec {OBSERVER_TAGGED_HELPER_CAPTURE_STDOUT_FD}>"${stdout_path}" || {
        set +C
        return 1
    }
    exec {OBSERVER_TAGGED_HELPER_CAPTURE_STDERR_FD}>"${stderr_path}" || {
        set +C
        exec {OBSERVER_TAGGED_HELPER_CAPTURE_STDOUT_FD}>&-
        return 1
    }
    set +C
    stdout_device="$(stat -Lc '%d' "/proc/self/fd/${OBSERVER_TAGGED_HELPER_CAPTURE_STDOUT_FD}" 2>/dev/null || true)"
    stdout_inode="$(stat -Lc '%i' "/proc/self/fd/${OBSERVER_TAGGED_HELPER_CAPTURE_STDOUT_FD}" 2>/dev/null || true)"
    stderr_device="$(stat -Lc '%d' "/proc/self/fd/${OBSERVER_TAGGED_HELPER_CAPTURE_STDERR_FD}" 2>/dev/null || true)"
    stderr_inode="$(stat -Lc '%i' "/proc/self/fd/${OBSERVER_TAGGED_HELPER_CAPTURE_STDERR_FD}" 2>/dev/null || true)"
    if [[ ! "${stdout_device}" =~ ^[0-9]+$ || ! "${stdout_inode}" =~ ^[1-9][0-9]*$ ||
        ! "${stderr_device}" =~ ^[0-9]+$ || ! "${stderr_inode}" =~ ^[1-9][0-9]*$ ||
        "${stdout_device}" != "${runtime_device}" ||
        "${stderr_device}" != "${runtime_device}" ]]; then
        exec {OBSERVER_TAGGED_HELPER_CAPTURE_STDOUT_FD}>&-
        exec {OBSERVER_TAGGED_HELPER_CAPTURE_STDERR_FD}>&-
        return 2
    fi
    OBSERVER_TAGGED_HELPER_DIAGNOSTIC_PENDING=1
    OBSERVER_TAGGED_HELPER_DIAGNOSTIC_FINALIZED=0
    OBSERVER_TAGGED_HELPER_DIAGNOSTIC_STATUS=0
    OBSERVER_TAGGED_HELPER_DIAGNOSTIC_ERROR=""
    return 0
}

observer_close_tagged_helper_capture_fds()
{
    local status=0
    if [[ -n "${OBSERVER_TAGGED_HELPER_CAPTURE_STDOUT_FD:-}" ]]; then
        exec {OBSERVER_TAGGED_HELPER_CAPTURE_STDOUT_FD}>&- || status=1
        OBSERVER_TAGGED_HELPER_CAPTURE_STDOUT_FD=""
    fi
    if [[ -n "${OBSERVER_TAGGED_HELPER_CAPTURE_STDERR_FD:-}" ]]; then
        exec {OBSERVER_TAGGED_HELPER_CAPTURE_STDERR_FD}>&- || status=1
        OBSERVER_TAGGED_HELPER_CAPTURE_STDERR_FD=""
    fi
    return "${status}"
}

observer_finalize_tagged_helper_diagnostic()
{
    local writer helper_status timed_out identity_status
    if [[ "${OBSERVER_TAGGED_HELPER_DIAGNOSTIC_PENDING:-0}" != 1 ]]; then
        return 0
    fi
    if [[ "${OBSERVER_TAGGED_HELPER_DIAGNOSTIC_FINALIZED:-0}" == 1 ]]; then
        return "${OBSERVER_TAGGED_HELPER_DIAGNOSTIC_STATUS:-1}"
    fi
    observer_close_tagged_helper_capture_fds || {
        OBSERVER_TAGGED_HELPER_DIAGNOSTIC_ERROR="tagged-helper output descriptors could not be closed"
        OBSERVER_TAGGED_HELPER_DIAGNOSTIC_STATUS=1
        OBSERVER_TAGGED_HELPER_DIAGNOSTIC_FINALIZED=1
        return 1
    }
    writer="${OBSERVER_TAGGED_HELPER_DIAGNOSTIC_WRITER:-}"
    if [[ -z "${writer}" ]]; then
        writer="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/tools/write_large_ref_prefix_initialization.py"
    fi
    if [[ ! -f "${writer}" || -L "${writer}" ]]; then
        OBSERVER_TAGGED_HELPER_DIAGNOSTIC_ERROR="tagged-helper diagnostic writer is missing or symlinked"
        OBSERVER_TAGGED_HELPER_DIAGNOSTIC_STATUS=1
        OBSERVER_TAGGED_HELPER_DIAGNOSTIC_FINALIZED=1
        return 1
    fi
    helper_status="${OBSERVER_TAGGED_HELPER_EXIT_STATUS:-null}"
    timed_out="${OBSERVER_TAGGED_HELPER_TIMED_OUT:-0}"
    identity_status="${OBSERVER_TAGGED_HELPER_IDENTITY_STATUS:-not-observed}"
    if ! python3 "${writer}" \
        "${OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_FD}" \
        "${OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_DEVICE}" \
        "${OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_INODE}" \
        "${OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_FD}" \
        "${OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_DEVICE}" \
        "${OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_INODE}" \
        "${helper_status}" "${timed_out}" "${identity_status}"; then
        OBSERVER_TAGGED_HELPER_DIAGNOSTIC_ERROR="tagged-helper diagnostic artifact could not be preserved"
        OBSERVER_TAGGED_HELPER_DIAGNOSTIC_STATUS=1
        OBSERVER_TAGGED_HELPER_DIAGNOSTIC_FINALIZED=1
        return 1
    fi
    OBSERVER_TAGGED_HELPER_DIAGNOSTIC_STATUS=0
    OBSERVER_TAGGED_HELPER_DIAGNOSTIC_FINALIZED=1
    return 0
}

observer_run_tagged_helper()
{
    local label="$1"
    shift
    local process_pid capture=0
    if [[ -z "${label}" || "$#" == 0 ]]; then
        return 2
    fi
    if [[ -n "${OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_FD:-}" ]]; then
        observer_prepare_tagged_helper_capture || return $?
        capture=1
    fi
    (
        observer_close_sensitive_fds_in_child || exit 125
        if (( capture )); then
            local capture_helper="${OBSERVER_TAGGED_HELPER_CAPTURE_HELPER:-}"
            if [[ -z "${capture_helper}" ]]; then
                capture_helper="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/tools/run_bounded_helper.py"
            fi
            if [[ ! -f "${capture_helper}" || -L "${capture_helper}" ]]; then
                exit 125
            fi
            exec python3 "${capture_helper}" \
                --stdout-fd "${OBSERVER_TAGGED_HELPER_CAPTURE_STDOUT_FD}" \
                --stderr-fd "${OBSERVER_TAGGED_HELPER_CAPTURE_STDERR_FD}" \
                --limit "${OBSERVER_TAGGED_HELPER_CAPTURE_MAX_BYTES}" -- "$@"
        else
            exec "$@" >/dev/null 2>&1
        fi
    ) &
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
        observer_close_sensitive_fds_in_child || exit 125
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
            observer_record_prefix_signal_failure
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
    local status=0 helper_status=0
    OBSERVER_PREFIX_SCAN_ERROR=""
    if ! observer_prefix_scope_is_safe \
        "${runtime_root:-}" "${prefix_root:-}" "${prefix_pfx:-}"; then
        OBSERVER_PREFIX_SCAN_ERROR="dedicated prefix scope is not a validated directory"
        observer_record_cleanup_failure cleanup-prefix-scan scope-invalid
        return 1
    fi
    if [[ "${OBSERVER_PREFIX_INITIALIZED:-1}" == 0 ]]; then
        if ! observer_prefix_scan; then
            observer_record_cleanup_failure cleanup-prefix-scan scan-failed
            return 1
        fi
        if [[ "${#OBSERVER_PREFIX_IDENTITIES[@]}" == 0 ]]; then
            return 0
        fi
        if ! observer_signal_exact_prefix_identities TERM; then
            observer_record_prefix_signal_failure
            return 1
        fi
        observer_wait_prefix_quiescence \
            "${OBSERVER_CLEANUP_TERM_GRACE_TICKS:-20}" || true
        if ! observer_prefix_scan; then
            observer_record_cleanup_failure cleanup-prefix-scan scan-failed
            return 1
        fi
        if [[ "${#OBSERVER_PREFIX_IDENTITIES[@]}" != 0 ]]; then
            if ! observer_signal_exact_prefix_identities KILL; then
                observer_record_prefix_signal_failure
                return 1
            fi
            observer_wait_prefix_quiescence \
                "${OBSERVER_CLEANUP_KILL_GRACE_TICKS:-20}" || true
        fi
        if ! observer_prefix_scan; then
            observer_record_cleanup_failure cleanup-prefix-scan scan-failed
            return 1
        fi
        if [[ "${#OBSERVER_PREFIX_IDENTITIES[@]}" != 0 ]]; then
            observer_record_cleanup_failure cleanup-final-zero-proof processes-remain
        fi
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
        if [[ "${OBSERVER_TAGGED_HELPER_IDENTITY_ERROR:-0}" == 1 ]]; then
            observer_record_cleanup_failure cleanup-wineserver-helper helper-identity
        else
            observer_record_cleanup_failure cleanup-wineserver-helper helper-timeout
        fi
    else
        helper_status=0
        observer_run_wineserver_action -k || helper_status=$?
        if [[ "${helper_status}" != 0 ]]; then
            if [[ "${OBSERVER_WINESERVER_HELPER_TIMED_OUT:-0}" == 1 ]]; then
                status=1
                observer_record_cleanup_failure cleanup-wineserver-helper helper-timeout
            elif [[ "${OBSERVER_WINESERVER_HELPER_IDENTITY_ERROR:-0}" == 1 ||
                "${helper_status}" == 2 ]]; then
                status=1
                observer_record_cleanup_failure cleanup-wineserver-helper helper-identity
            fi
        fi
        # Do not create a second helper after a timeout.  The exact-prefix
        # scanner below is the only permitted termination path for the tracked
        # helper and all other exact-prefix processes.
        helper_status=0
        if [[ "${OBSERVER_WINESERVER_HELPER_TIMED_OUT:-0}" != 1 &&
            "${OBSERVER_WINESERVER_HELPER_IDENTITY_ERROR:-0}" != 1 ]]; then
            observer_run_wineserver_action -w || helper_status=$?
        fi
        if [[ "${helper_status}" != 0 ]]; then
            if [[ "${OBSERVER_WINESERVER_HELPER_TIMED_OUT:-0}" == 1 ]]; then
                status=1
                observer_record_cleanup_failure cleanup-wineserver-helper helper-timeout
            elif [[ "${OBSERVER_WINESERVER_HELPER_IDENTITY_ERROR:-0}" == 1 ||
                "${helper_status}" == 2 ]]; then
                status=1
                observer_record_cleanup_failure cleanup-wineserver-helper helper-identity
            fi
        fi
        if [[ "${OBSERVER_WINESERVER_HELPER_IDENTITY_ERROR:-0}" == 1 ]]; then
            status=1
            observer_record_cleanup_failure cleanup-wineserver-helper helper-identity
        fi
    fi
    if ! observer_wait_prefix_quiescence \
        "${OBSERVER_WINESERVER_GRACE_TICKS:-20}"; then
        if [[ -n "${OBSERVER_PREFIX_SCAN_ERROR:-}" ]]; then
            observer_record_cleanup_failure cleanup-prefix-scan scan-failed
            return 1
        fi
        if ! observer_signal_exact_prefix_identities TERM; then
            observer_record_prefix_signal_failure
            return 1
        fi
        observer_wait_prefix_quiescence \
            "${OBSERVER_CLEANUP_TERM_GRACE_TICKS:-20}" || true
        if ! observer_prefix_scan; then
            observer_record_cleanup_failure cleanup-prefix-scan scan-failed
            return 1
        fi
        if [[ "${#OBSERVER_PREFIX_IDENTITIES[@]}" != 0 ]]; then
            if ! observer_signal_exact_prefix_identities KILL; then
                observer_record_prefix_signal_failure
                return 1
            fi
            observer_wait_prefix_quiescence \
                "${OBSERVER_CLEANUP_KILL_GRACE_TICKS:-20}" || true
        fi
    fi
    if ! observer_prefix_scan; then
        observer_record_cleanup_failure cleanup-prefix-scan scan-failed
        return 1
    fi
    if [[ "${#OBSERVER_PREFIX_IDENTITIES[@]}" != 0 ]]; then
        OBSERVER_PREFIX_SCAN_ERROR="exact dedicated-prefix processes remain"
        observer_record_cleanup_failure cleanup-final-zero-proof processes-remain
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
        observer_record_cleanup_failure cleanup-reentrant cleanup-reentrant
        return 1
    fi
    OBSERVER_RUNNER_CLEANUP_RUNNING=1
    if [[ -n "${external_capture_pid:-}" ]]; then
        observer_wait_and_escalate "${external_capture_pid}" 20 || true
        if [[ "${OBSERVER_WAIT_REAPED:-0}" != 1 ]]; then
            status=1
            OBSERVER_PREFIX_SCAN_ERROR="observer remained active after bounded wait; exact-prefix pidfd cleanup was deferred"
            observer_record_cleanup_failure cleanup-tracked-finalization tracked-process-finalization
            if declare -F record_external_failure >/dev/null 2>&1; then
                record_external_failure "${OBSERVER_PREFIX_SCAN_ERROR}"
            fi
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
            "external observer" || {
                status=1
                observer_record_cleanup_failure cleanup-tracked-finalization tracked-process-finalization
            }
        if [[ "${OBSERVER_TRACKED_PROCESS_FINALIZED:-0}" == 1 ]]; then
            external_capture_pid=""
        fi
    fi
    if [[ -n "${launcher_pid:-}" ]]; then
        observer_finalize_tracked_process \
            "${launcher_pid}" "${launcher_starttime:-}" launcher || status=1
        if [[ "${OBSERVER_TRACKED_PROCESS_FINALIZED:-0}" != 1 ]]; then
            observer_record_cleanup_failure cleanup-tracked-finalization tracked-process-finalization
        fi
        if [[ "${OBSERVER_TRACKED_PROCESS_FINALIZED:-0}" == 1 ]]; then
            launcher_pid=""
        fi
    fi
    if [[ -n "${OBSERVER_WINESERVER_HELPER_PID:-}" ]]; then
        observer_finalize_tracked_process \
            "${OBSERVER_WINESERVER_HELPER_PID}" \
            "${OBSERVER_WINESERVER_HELPER_STARTTIME:-}" \
            wineserver-helper || {
                status=1
                observer_record_cleanup_failure cleanup-tracked-finalization tracked-process-finalization
            }
        if [[ "${OBSERVER_TRACKED_PROCESS_FINALIZED:-0}" == 1 ]]; then
            OBSERVER_WINESERVER_HELPER_PID=""
            OBSERVER_WINESERVER_HELPER_STARTTIME=""
        fi
    fi
    if [[ -n "${OBSERVER_TAGGED_HELPER_PID:-}" ]]; then
        observer_finalize_tracked_process \
            "${OBSERVER_TAGGED_HELPER_PID}" \
            "${OBSERVER_TAGGED_HELPER_STARTTIME:-}" \
            "${OBSERVER_TAGGED_HELPER_LABEL:-tagged-helper}" || {
                status=1
                observer_record_cleanup_failure cleanup-tracked-finalization tracked-process-finalization
            }
        if [[ "${OBSERVER_TRACKED_PROCESS_FINALIZED:-0}" == 1 ]]; then
            OBSERVER_TAGGED_HELPER_PID=""
            OBSERVER_TAGGED_HELPER_STARTTIME=""
        fi
    fi
    OBSERVER_RUNNER_CLEANUP_STATUS="${status}"
    if [[ "${status}" != 0 && -z "${OBSERVER_CLEANUP_STAGE:-}" ]]; then
        observer_record_cleanup_failure cleanup-unknown unknown
    fi
    OBSERVER_RUNNER_CLEANUP_DONE=1
    OBSERVER_RUNNER_CLEANUP_RUNNING=0
    return "${status}"
}

observer_runtime_root_text_is_safe()
{
    local value="${1:-}" byte_count
    if [[ -z "${value}" ]]; then
        return 1
    fi
    byte_count="$(LC_ALL=C printf '%s' "${value}" | LC_ALL=C wc -c)" || return 1
    if [[ ! "${byte_count}" =~ ^[0-9]+$ ]] || (( 10#${byte_count} > 4096 )); then
        return 1
    fi
    # Keep the retained-root report one bounded printable record.  Spaces are
    # valid in project paths; control and non-ASCII bytes are not.
    if ! (LC_ALL=C; [[ "${value}" != *[![:print:]]* ]]); then
        return 1
    fi
    return 0
}

observer_finalize_runtime_root_retained()
{
    local root="${runtime_root:-}"
    local operational_root="${OBSERVER_DESCRIPTOR_RUNTIME_ROOT:-${runtime_root:-}}"
    local public_root="${OBSERVER_DESCRIPTOR_PUBLIC_RUNTIME_ROOT:-${root}}"
    local runtime_fd runtime_device runtime_inode
    local canonical_root actual_device actual_inode
    # A failed retry must not inherit a prior success claim.
    unset OBSERVER_RUNTIME_ROOT_RETAINED OBSERVER_RUNTIME_ROOT_RETAINED_PATH \
        OBSERVER_RUNTIME_ROOT_RETAINED_DEVICE OBSERVER_RUNTIME_ROOT_RETAINED_INODE \
        2>/dev/null || true
    if [[ "${OBSERVER_RUNNER_CLEANUP_DONE:-0}" != 1 ||
        "${OBSERVER_RUNNER_CLEANUP_STATUS:-1}" != 0 ]] ||
        ! observer_runtime_root_text_is_safe "${root}" ||
        [[ -L "${root}" || ! -d "${root}" ]]; then
        observer_record_cleanup_failure runtime-retain-precondition retain-precondition
        return 1
    fi
    if ! observer_prefix_scope_is_safe \
        "${operational_root}" "${prefix_root:-}" "${prefix_pfx:-}" ||
        ! observer_prefix_scan ||
        [[ "${#OBSERVER_PREFIX_IDENTITIES[@]}" != 0 ]]; then
        OBSERVER_PREFIX_SCAN_ERROR="runtime root retention lacked exact zero-process proof"
        observer_record_cleanup_failure runtime-retain-precondition zero-proof-failed
        return 1
    fi
    canonical_root="${OBSERVER_PREFIX_RUNTIME_ROOT:-}"
    # The public root/canonical-root identity relation remains an explicit
    # retained-root invariant: "${root}" != "${canonical_root}" is refusal.
    if [[ -z "${canonical_root}" || "${operational_root}" != "${canonical_root}" ]]; then
        observer_record_cleanup_failure runtime-retain-precondition identity-failed
        return 1
    fi
    runtime_fd="${OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD:-}"
    runtime_device="${OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE:-}"
    runtime_inode="${OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE:-}"
    if [[ ! "${runtime_fd}" =~ ^[1-9][0-9]*$ || "${runtime_fd}" -lt 3 ||
        ! "${runtime_device}" =~ ^[0-9]+$ ||
        ! "${runtime_inode}" =~ ^[1-9][0-9]*$ ||
        ! -d "/proc/self/fd/${runtime_fd}" ]]; then
        observer_record_cleanup_failure runtime-retain-precondition retain-precondition
        return 1
    fi
    actual_device="$(stat -Lc '%d' -- "/proc/self/fd/${runtime_fd}" 2>/dev/null || true)"
    actual_inode="$(stat -Lc '%i' -- "/proc/self/fd/${runtime_fd}" 2>/dev/null || true)"
    if [[ "${actual_device}" != "${runtime_device}" ||
        "${actual_inode}" != "${runtime_inode}" ]]; then
        observer_record_cleanup_failure runtime-retain-precondition identity-failed
        return 1
    fi
    actual_device="$(stat -Lc '%d' -- "${operational_root}" 2>/dev/null || true)"
    actual_inode="$(stat -Lc '%i' -- "${operational_root}" 2>/dev/null || true)"
    if [[ "${actual_device}" != "${runtime_device}" ||
        "${actual_inode}" != "${runtime_inode}" ]]; then
        observer_record_cleanup_failure runtime-retain-precondition identity-failed
        return 1
    fi
    if [[ "${root}" == *$'\n'* || "${root}" == *$'\r'* ]]; then
        observer_record_cleanup_failure runtime-retain-precondition identity-failed
        return 1
    fi
    OBSERVER_RUNTIME_ROOT_RETAINED=1
    OBSERVER_RUNTIME_ROOT_RETAINED_PATH="${public_root}"
    OBSERVER_RUNTIME_ROOT_RETAINED_DEVICE="${runtime_device}"
    OBSERVER_RUNTIME_ROOT_RETAINED_INODE="${runtime_inode}"
    export OBSERVER_RUNTIME_ROOT_RETAINED OBSERVER_RUNTIME_ROOT_RETAINED_PATH \
        OBSERVER_RUNTIME_ROOT_RETAINED_DEVICE OBSERVER_RUNTIME_ROOT_RETAINED_INODE
    printf 'runtime-root-retained path=%s device=%s inode=%s\n' \
        "${root}" "${runtime_device}" "${runtime_inode}"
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
