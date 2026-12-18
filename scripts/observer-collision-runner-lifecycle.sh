#!/usr/bin/env bash

# Collision-runner lifecycle state and traps. This is sourced only after the
# runner has created and descriptor-bound its capture/runtime roots. The
# authenticated parent retains those descriptors; runtime/diagnostic children
# must use observer_exec_without_sensitive_fds before exec.

OBSERVER_RETENTION_ATTEMPTED=0
OBSERVER_RETENTION_STATUS=1
OBSERVER_CLEANUP_MARKER_ATTEMPTED=0
OBSERVER_CLEANUP_MARKER_STATUS=0
OBSERVER_NATIVE_OUTCOME_ATTEMPTED=0
OBSERVER_NATIVE_OUTCOME_STATUS=0
OBSERVER_NATIVE_OUTCOME_STAGE="terminal"
OBSERVER_NATIVE_OUTCOME_REASON="runner-not-success"
# Only a version-specific runner may opt into a separately authenticated
# terminal reason.  Reset inherited state so an outer environment cannot
# bypass the ordinary failed-body classification.
OBSERVER_NATIVE_OUTCOME_PRESERVE_TERMINAL_REASON=0

# These are private boundary statuses, never serialized as child statuses.
# They distinguish a setup telemetry failure from an arbitrary publisher exit
# while retaining the public outer 125 fail-closed result.
OBSERVER_TELEMETRY_SENSITIVE_FD_BOUNDARY_STATUS=120
OBSERVER_TELEMETRY_SOURCE_AUTHENTICATION_STATUS=121
OBSERVER_TELEMETRY_PUBLISHER_EXECUTION_STATUS=122

observer_native_outcome_set_progress()
{
    local stage="$1"
    local reason="$2"
    case "${stage}:${reason}" in
        launch:launch-failed|launch:telemetry-publication-failed|launch:telemetry-sensitive-fd-boundary-failed|launch:telemetry-source-authentication-failed|launch:telemetry-publisher-execution-failed|admission:admission-failed|admission:staging-failed|admission:staged-surface-failed|native-log:native-log-missing|native-log:native-log-unreadable|native-log:native-log-refused|publication:publication-failed|terminal:body-failed|terminal:runner-not-success|terminal:signal-terminated)
            OBSERVER_NATIVE_OUTCOME_STAGE="${stage}"
            OBSERVER_NATIVE_OUTCOME_REASON="${reason}"
            return 0
            ;;
        *)
            return 2
            ;;
    esac
}

# Execute a trusted Python publisher from bytes authenticated in this boundary.
# The publisher pathname is only an input to the loader: the publisher itself is
# never executed by pathname.  The capture directory descriptor is the only
# registered sensitive descriptor intentionally retained across this child
# boundary.  The shell helpers remain reviewed local source, not immutable
# same-UID authentication of this function or its callers.
observer_exec_authenticated_python_source()
{
    local source_path="${1:-}"
    local expected_hash="${2:-}"
    shift 2 || return 125
    if [[ -z "${source_path}" || -z "${expected_hash}" ||
        ! "${expected_hash}" =~ ^[0-9a-f]{64}$ ]]; then
        return "${OBSERVER_TELEMETRY_SOURCE_AUTHENTICATION_STATUS}"
    fi
    if [[ ! "${capture_directory_fd:-}" =~ ^[1-9][0-9]*$ ]]; then
        return "${OBSERVER_TELEMETRY_SENSITIVE_FD_BOUNDARY_STATUS}"
    fi
    (
        observer_close_sensitive_fds_except "${capture_directory_fd}" || \
            exit "${OBSERVER_TELEMETRY_SENSITIVE_FD_BOUNDARY_STATUS}"
        set +e
        python3 -I - "${source_path}" "${expected_hash}" "$@" <<'PY'
import hashlib
import contextlib
import os
import re
import stat
import sys

MAX_SOURCE_BYTES = 4 * 1024 * 1024


SOURCE_AUTHENTICATION_FAILURE = 121
PUBLISHER_EXECUTION_FAILURE = 122
PUBLISHER_COMPLETION_TOKEN = b"OGC-PUBLISHER-COMPLETED-V1\\n"


def refuse():
    raise SystemExit(SOURCE_AUTHENTICATION_FAILURE)


source_path = sys.argv[1]
expected_hash = sys.argv[2]
publisher_args = sys.argv[3:]
if (not os.path.isabs(source_path) or
        os.path.realpath(source_path) != source_path or
        not re.fullmatch(r"[0-9a-f]{64}", expected_hash)):
    refuse()
try:
    before = os.lstat(source_path)
except (OSError, ValueError):
    refuse()
if (not stat.S_ISREG(before.st_mode) or before.st_uid != os.getuid() or
        (before.st_mode & 0o022) != 0 or before.st_size <= 0 or
        before.st_size > MAX_SOURCE_BYTES):
    refuse()
flags = os.O_RDONLY | getattr(os, "O_CLOEXEC", 0) | getattr(os, "O_NOFOLLOW", 0)
try:
    source_fd = os.open(source_path, flags)
except OSError:
    refuse()
try:
    opened = os.fstat(source_fd)
    identity = (before.st_dev, before.st_ino, before.st_mode, before.st_size,
                before.st_uid, before.st_gid, before.st_mtime_ns,
                before.st_ctime_ns)
    if ((opened.st_dev, opened.st_ino, opened.st_mode, opened.st_size,
         opened.st_uid, opened.st_gid, opened.st_mtime_ns,
         opened.st_ctime_ns) != identity or
            not stat.S_ISREG(opened.st_mode) or opened.st_uid != os.getuid() or
            (opened.st_mode & 0o022) != 0):
        refuse()
    remaining = opened.st_size
    chunks = []
    while remaining:
        chunk = os.read(source_fd, min(65536, remaining))
        if not chunk:
            refuse()
        chunks.append(chunk)
        remaining -= len(chunk)
    if os.read(source_fd, 1):
        refuse()
    after = os.fstat(source_fd)
    if ((after.st_dev, after.st_ino, after.st_mode, after.st_size,
         after.st_uid, after.st_gid, after.st_mtime_ns,
         after.st_ctime_ns) != identity or
            hashlib.sha256(b"".join(chunks)).hexdigest() != expected_hash):
        refuse()
except (OSError, ValueError):
    refuse()
finally:
    os.close(source_fd)
try:
    path_after = os.lstat(source_path)
except (OSError, ValueError):
    refuse()
if ((path_after.st_dev, path_after.st_ino, path_after.st_mode, path_after.st_size,
     path_after.st_uid, path_after.st_gid, path_after.st_mtime_ns,
     path_after.st_ctime_ns) != identity or
        not stat.S_ISREG(path_after.st_mode) or path_after.st_uid != os.getuid() or
        (path_after.st_mode & 0o022) != 0):
    refuse()
source_bytes = b"".join(chunks)
try:
    source_code = compile(source_bytes, source_path, "exec", dont_inherit=True)
except (SyntaxError, ValueError, TypeError):
    refuse()
try:
    completion_read, completion_write = os.pipe2(os.O_CLOEXEC)
except (AttributeError, OSError):
    refuse()
try:
    publisher_pid = os.fork()
except (AttributeError, OSError):
    try:
        os.close(completion_read)
        os.close(completion_write)
    except OSError:
        pass
    refuse()
if publisher_pid == 0:
    # The publisher executes only after the loader has authenticated and
    # compiled its bytes.  A completion token is required in addition to a
    # zero exit status, so os._exit(0), a signal, or an arbitrary child exit
    # cannot masquerade as normal publisher completion.
    try:
        os.close(completion_read)
        quiet_fd = os.open(os.devnull, os.O_WRONLY | getattr(os, "O_CLOEXEC", 0))
        os.dup2(quiet_fd, 1)
        os.dup2(quiet_fd, 2)
        if quiet_fd not in (1, 2):
            os.close(quiet_fd)
        sys.argv = [source_path, *publisher_args]
        namespace = {
            "__name__": "__main__",
            "__file__": source_path,
            "__package__": None,
            "__cached__": None,
        }
        try:
            with open(os.devnull, "w", encoding="ascii") as quiet:
                with contextlib.redirect_stdout(quiet), contextlib.redirect_stderr(quiet):
                    exec(source_code, namespace, namespace)
        except SystemExit as error:
            # Only SystemExit(None) and SystemExit(0) represent a controlled
            # publisher completion.  All publisher-selected statuses and
            # exceptions become one ordinary child-failure value.
            if not (error.code is None or
                    (isinstance(error.code, int) and error.code == 0)):
                os._exit(PUBLISHER_EXECUTION_FAILURE)
        except BaseException:
            os._exit(PUBLISHER_EXECUTION_FAILURE)
        offset = 0
        while offset < len(PUBLISHER_COMPLETION_TOKEN):
            written = os.write(completion_write, PUBLISHER_COMPLETION_TOKEN[offset:])
            if written <= 0:
                os._exit(PUBLISHER_EXECUTION_FAILURE)
            offset += written
        os._exit(0)
    except BaseException:
        os._exit(PUBLISHER_EXECUTION_FAILURE)

try:
    os.close(completion_write)
except OSError:
    try:
        os.close(completion_read)
    except OSError:
        pass
    raise SystemExit(SOURCE_AUTHENTICATION_FAILURE)
try:
    while True:
        try:
            waited_pid, child_status = os.waitpid(publisher_pid, 0)
            break
        except InterruptedError:
            continue
except OSError:
    try:
        os.close(completion_read)
    except OSError:
        pass
    raise SystemExit(SOURCE_AUTHENTICATION_FAILURE)
try:
    completion = bytearray()
    while len(completion) <= len(PUBLISHER_COMPLETION_TOKEN):
        chunk = os.read(completion_read, len(PUBLISHER_COMPLETION_TOKEN) + 1 - len(completion))
        if not chunk:
            break
        completion.extend(chunk)
except OSError:
    completion = bytearray()
finally:
    try:
        os.close(completion_read)
    except OSError:
        pass
if (waited_pid != publisher_pid or
        not os.WIFEXITED(child_status) or
        os.WEXITSTATUS(child_status) != 0 or
        bytes(completion) != PUBLISHER_COMPLETION_TOKEN):
    raise SystemExit(PUBLISHER_EXECUTION_FAILURE)
raise SystemExit(0)
PY
        loader_status="$?"
        case "${loader_status}" in
            0) exit 0 ;;
            "${OBSERVER_TELEMETRY_SOURCE_AUTHENTICATION_STATUS}") exit "${OBSERVER_TELEMETRY_SOURCE_AUTHENTICATION_STATUS}" ;;
            *) exit "${OBSERVER_TELEMETRY_PUBLISHER_EXECUTION_STATUS}" ;;
        esac
    )
}

observer_write_native_outcome()
{
    local body_status="$1"
    local cleanup_status="$2"
    local retention_status="$3"
    local stage="${OBSERVER_NATIVE_OUTCOME_STAGE}"
    local reason="${OBSERVER_NATIVE_OUTCOME_REASON}"
    local status="failed"
    if [[ "${cleanup_status}" != 0 ]]; then
        stage="cleanup"
        reason="cleanup-failed"
    elif [[ "${retention_status}" != 0 ]]; then
        stage="retention"
        reason="retention-failed"
    elif [[ "${body_status}" == 0 && "${runner_final_success:-0}" == 1 ]]; then
        stage="terminal"
        reason="complete"
        status="success"
    elif [[ "${stage}" != launch && "${stage}" != admission &&
        "${stage}" != native-log && "${stage}" != publication &&
        "${reason}" != signal-terminated &&
        "${OBSERVER_NATIVE_OUTCOME_PRESERVE_TERMINAL_REASON:-0}" != 1 ]]; then
        stage="terminal"
        if [[ "${body_status}" == 0 ]]; then
            reason="runner-not-success"
        else
            reason="body-failed"
        fi
    fi
    if [[ "${OBSERVER_NATIVE_OUTCOME_ENABLED:-0}" != 1 ]]; then
        return 0
    fi
    if [[ "${OBSERVER_NATIVE_OUTCOME_ATTEMPTED}" == 1 ]]; then
        return "${OBSERVER_NATIVE_OUTCOME_STATUS}"
    fi
    OBSERVER_NATIVE_OUTCOME_ATTEMPTED=1
    if [[ ! "${capture_directory_fd:-}" =~ ^[1-9][0-9]*$ ||
        ! "${capture_directory_device:-}" =~ ^[0-9]+$ ||
        ! "${capture_directory_inode:-}" =~ ^[1-9][0-9]*$ ||
        ! -f "${native_outcome_writer:-}" || -L "${native_outcome_writer}" ]]; then
        OBSERVER_NATIVE_OUTCOME_STATUS=1
        return 1
    fi
    if ! observer_exec_authenticated_python_source \
        "${native_outcome_writer}" "${native_outcome_writer_sha256:-}" \
        "${capture_directory_fd}" "${capture_directory_device}" \
        "${capture_directory_inode}" "${stage}" "${status}" \
        "${body_status}" "${cleanup_status}" "${retention_status}" "${reason}"; then
        OBSERVER_NATIVE_OUTCOME_STATUS=1
        return 1
    fi
    OBSERVER_NATIVE_OUTCOME_STATUS=0
    return 0
}

observer_finalize_collision_retention_once()
{
    if [[ "${OBSERVER_RETENTION_ATTEMPTED}" == 1 ]]; then
        return "${OBSERVER_RETENTION_STATUS}"
    fi
    OBSERVER_RETENTION_ATTEMPTED=1
    OBSERVER_RETENTION_STATUS=0
    observer_finalize_runtime_root_retained || OBSERVER_RETENTION_STATUS="$?"
    return "${OBSERVER_RETENTION_STATUS}"
}

observer_finalize_collision_retention_for_refusal()
{
    if ! observer_finalize_collision_retention_once; then
        echo "Collision loader refusal could not prove runtime-root retention; failure will remain fail-closed." >&2
    fi
    return 0
}

# Complete the developer-only full-prelaunch staging diagnostic.  A successful
# setup artifact is evidence of staging only, never of a native launch; disable
# native terminal publication before cleanup/retention so this branch cannot
# fabricate NativeRunOutcome success.  The caller must invoke this only after
# the prelaunch helper returned success.
observer_complete_collision_staging_only()
{
    if [[ "${OBSERVER_PRELAUNCH_SETUP_FINALIZED:-0}" != 1 ||
        "${OBSERVER_PRELAUNCH_SETUP_STATUS:-1}" != 0 ||
        "${OBSERVER_PRELAUNCH_SETUP_RESULT_STATUS:-}" != success ]]; then
        return 125
    fi
    OBSERVER_NATIVE_OUTCOME_ENABLED=0
    if ! observer_runner_cleanup 0; then
        return 1
    fi
    if ! observer_finalize_collision_retention_once; then
        return 1
    fi
    runner_final_success=1
    trap - EXIT INT TERM
    printf '%s\n' 'Collision loader prelaunch staging completed.'
    return 0
}

observer_write_cleanup_failure()
{
    local cleanup_status="$1"
    local retain_status=0
    if [[ "${OBSERVER_RETENTION_ATTEMPTED}" == 1 ]]; then
        retain_status="${OBSERVER_RETENTION_STATUS}"
    fi
    if [[ "${cleanup_status}" == 0 &&
        ( "${OBSERVER_RETENTION_ATTEMPTED}" != 1 || "${retain_status}" == 0 ) ]]; then
        return 0
    fi
    if [[ "${OBSERVER_CLEANUP_MARKER_ATTEMPTED}" == 1 ]]; then
        return "${OBSERVER_CLEANUP_MARKER_STATUS}"
    fi
    OBSERVER_CLEANUP_MARKER_ATTEMPTED=1
    local stage="${OBSERVER_CLEANUP_STAGE:-cleanup-unknown}"
    local reason="${OBSERVER_CLEANUP_REASON:-unknown}"
    printf 'Collision loader cleanup failure stage=%s reason=%s cleanup_status=%s retain_status=%s\n' \
        "${stage}" "${reason}" "${cleanup_status}" "${retain_status}" >&2
    if [[ ! "${capture_directory_fd:-}" =~ ^[1-9][0-9]*$ ||
        ! "${capture_directory_device:-}" =~ ^[0-9]+$ ||
        ! "${capture_directory_inode:-}" =~ ^[1-9][0-9]*$ ||
        ! -f "${cleanup_evidence_writer}" || -L "${cleanup_evidence_writer}" ]]; then
        echo "Collision loader cleanup telemetry precondition failed." >&2
        OBSERVER_CLEANUP_MARKER_STATUS=1
        return 1
    fi
    if ! (
        observer_close_sensitive_fds_except "${capture_directory_fd}" || exit 125
        exec python3 "${cleanup_evidence_writer}" \
            "${capture_directory_fd}" "${capture_directory_device}" \
            "${capture_directory_inode}" "${stage}" "${reason}" \
            "${cleanup_status}" "${retain_status}" \
            "${OBSERVER_CGROUP_SCOPE_ENABLED:-0}" \
            --event collision-loader-cleanup-failure
    ); then
        OBSERVER_CLEANUP_MARKER_STATUS=1
        return 1
    fi
    OBSERVER_CLEANUP_MARKER_STATUS=0
    return 0
}

cleanup()
{
    observer_runner_cleanup "$@"
}

observer_handle_signal()
{
    local exit_status="$1"
    local cleanup_status=0
    local retention_status=0
    local marker_status=0
    local outcome_status=0
    set +e
    cleanup 1 >/dev/null 2>&1
    cleanup_status="$?"
    if [[ "${OBSERVER_NATIVE_OUTCOME_ENABLED:-0}" == 1 ]]; then
        observer_finalize_collision_retention_once >/dev/null 2>&1
        retention_status="$?"
    fi
    observer_write_cleanup_failure "${cleanup_status}" || marker_status="$?"
    observer_native_outcome_set_progress terminal signal-terminated || true
    observer_write_native_outcome "${exit_status}" "${cleanup_status}" "${retention_status}" || outcome_status="$?"
    if [[ "${cleanup_status}" != 0 ]]; then
        echo "Collision loader signal cleanup failed; runtime evidence was preserved at ${capture_directory}." >&2
    fi
    trap - EXIT INT TERM
    if [[ "${marker_status}" != 0 || "${outcome_status}" != 0 ]]; then
        echo "Collision loader cleanup telemetry failed; refusing success." >&2
        exit 125
    fi
    exit "${exit_status}"
}

observer_exit_cleanup()
{
    local body_status="$?"
    local cleanup_status=0
    local retention_status=0
    local marker_status=0
    local outcome_status=0
    set +e
    cleanup 1 >/dev/null 2>&1
    cleanup_status="$?"
    if [[ "${OBSERVER_NATIVE_OUTCOME_ENABLED:-0}" == 1 ]]; then
        observer_finalize_collision_retention_once >/dev/null 2>&1
        retention_status="$?"
    fi
    observer_write_cleanup_failure "${cleanup_status}" || marker_status="$?"
    observer_write_native_outcome "${body_status}" "${cleanup_status}" "${retention_status}" || outcome_status="$?"
    if [[ "${cleanup_status}" != 0 ]]; then
        echo "Collision loader EXIT cleanup failed; runtime evidence was preserved at ${capture_directory}." >&2
    fi
    trap - EXIT INT TERM
    if [[ "${marker_status}" != 0 || "${outcome_status}" != 0 ]]; then
        echo "Collision loader cleanup telemetry failed; refusing success." >&2
        exit 125
    fi
    if [[ "${body_status}" == 0 &&
        ( "${cleanup_status}" != 0 ||
          ( "${OBSERVER_RETENTION_ATTEMPTED}" == 1 && "${OBSERVER_RETENTION_STATUS}" != 0 ) ||
          "${runner_final_success}" != 1 ) ]]; then
        exit 1
    fi
    return "${body_status}"
}

trap 'observer_exit_cleanup' EXIT
trap 'observer_handle_signal 130' INT
trap 'observer_handle_signal 143' TERM
