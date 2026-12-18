#!/usr/bin/env bash

# Shared collision-runner prelaunch boundary.  It owns prefix initialization,
# registry add/readback, and full-mode staging preconditions.  It never starts
# Gamescope or a game.  The parent retains authenticated descriptors; every
# helper/staging child closes them before exec.

OBSERVER_PRELAUNCH_SETUP_FINALIZED=0
OBSERVER_PRELAUNCH_SETUP_STATUS=0
OBSERVER_PRELAUNCH_SETUP_RESULT_STATUS=""
OBSERVER_PRELAUNCH_SETUP_ERROR=""
OBSERVER_COLLISION_PROFILE_ATTESTATION_OUTPUT=""
OBSERVER_COLLISION_REGISTRY_ATTESTATION_OUTPUT=""

observer_collision_prelaunch_note_telemetry_failure()
{
    case "${OBSERVER_PRELAUNCH_SETUP_ERROR:-}" in
        telemetry-precondition|telemetry-write|telemetry-sensitive-fd-boundary|\
        telemetry-source-authentication|telemetry-publisher-execution)
            if declare -F observer_native_outcome_set_progress >/dev/null 2>&1; then
                local telemetry_reason="telemetry-publication-failed"
                case "${OBSERVER_PRELAUNCH_SETUP_ERROR}" in
                    telemetry-sensitive-fd-boundary)
                        telemetry_reason="telemetry-sensitive-fd-boundary-failed" ;;
                    telemetry-source-authentication)
                        telemetry_reason="telemetry-source-authentication-failed" ;;
                    telemetry-publisher-execution)
                        telemetry_reason="telemetry-publisher-execution-failed" ;;
                esac
                observer_native_outcome_set_progress launch \
                    "${telemetry_reason}" || true
            fi
            ;;
    esac
}

observer_collision_prelaunch_write()
{
    local stage="$1" status="$2" child_status="$3" reason="$4"
    local writer="${prelaunch_setup_writer:-}"
    if [[ "${OBSERVER_PRELAUNCH_SETUP_FINALIZED}" == 1 ]]; then
        return "${OBSERVER_PRELAUNCH_SETUP_STATUS}"
    fi
    OBSERVER_PRELAUNCH_SETUP_FINALIZED=1
    OBSERVER_PRELAUNCH_SETUP_RESULT_STATUS=""
    if [[ -z "${writer}" ]]; then
        writer="${project_root}/tools/write_collision_prelaunch_setup.py"
    fi
    if [[ ! -f "${writer}" || -L "${writer}" ||
        ! "${capture_directory_fd:-}" =~ ^[1-9][0-9]*$ ||
        ! "${capture_directory_device:-}" =~ ^[0-9]+$ ||
        ! "${capture_directory_inode:-}" =~ ^[1-9][0-9]*$ ]]; then
        OBSERVER_PRELAUNCH_SETUP_ERROR="telemetry-precondition"
        OBSERVER_PRELAUNCH_SETUP_STATUS=1
        observer_collision_prelaunch_note_telemetry_failure
        return 1
    fi
    local writer_status=0
    observer_exec_authenticated_python_source \
        "${writer}" "${prelaunch_setup_writer_sha256:-}" \
        "${capture_directory_fd}" "${capture_directory_device}" \
        "${capture_directory_inode}" "${stage}" "${status}" \
        "${child_status}" "${reason}" || writer_status="$?"
    if [[ "${writer_status}" != 0 ]]; then
        case "${writer_status}" in
            "${OBSERVER_TELEMETRY_SENSITIVE_FD_BOUNDARY_STATUS:-120}")
                OBSERVER_PRELAUNCH_SETUP_ERROR="telemetry-sensitive-fd-boundary" ;;
            "${OBSERVER_TELEMETRY_SOURCE_AUTHENTICATION_STATUS:-121}")
                OBSERVER_PRELAUNCH_SETUP_ERROR="telemetry-source-authentication" ;;
            "${OBSERVER_TELEMETRY_PUBLISHER_EXECUTION_STATUS:-122}")
                OBSERVER_PRELAUNCH_SETUP_ERROR="telemetry-publisher-execution" ;;
            *)
                OBSERVER_PRELAUNCH_SETUP_ERROR="telemetry-write" ;;
        esac
        OBSERVER_PRELAUNCH_SETUP_STATUS=1
        observer_collision_prelaunch_note_telemetry_failure
        return 1
    fi
    OBSERVER_PRELAUNCH_SETUP_STATUS=0
    OBSERVER_PRELAUNCH_SETUP_RESULT_STATUS="${status}"
    return 0
}

observer_collision_prelaunch_fail()
{
    local stage="$1" child_status="$2" reason="$3"
    if ! observer_collision_prelaunch_write \
        "${stage}" failed "${child_status}" "${reason}"; then
        echo "Collision prelaunch telemetry failed closed." >&2
        return 125
    fi
    return 1
}

observer_collision_prelaunch_success()
{
    local stage="$1" reason="$2"
    if ! observer_collision_prelaunch_write "${stage}" success 0 "${reason}"; then
        echo "Collision prelaunch telemetry failed closed." >&2
        return 125
    fi
    return 0
}

observer_collision_prelaunch_child_boundary_safe()
{
    local fd
    for fd in ${OBSERVER_SENSITIVE_FDS:-}; do
        if [[ ! "${fd}" =~ ^[1-9][0-9]*$ ||
            ! -e "/proc/self/fd/${fd}" ]]; then
            return 1
        fi
    done
    return 0
}

observer_collision_prelaunch_child()
{
    local status=0 had_errexit=0
    if ! observer_collision_prelaunch_child_boundary_safe; then
        return 125
    fi
    case "$-" in
        *e*) had_errexit=1; set +e ;;
    esac
    (
        observer_exec_without_sensitive_fds "$@"
    ) >/dev/null 2>&1
    status="$?"
    if [[ "${had_errexit}" == 1 ]]; then
        set -e
    fi
    return "${status}"
}

observer_collision_prelaunch_child_capture()
{
    if ! observer_collision_prelaunch_child_boundary_safe; then
        return 125
    fi
    observer_exec_without_sensitive_fds "$@"
}

observer_collision_prelaunch_child_capture_keep_fd()
{
    local keep_fd="$1"
    shift
    if ! observer_collision_prelaunch_child_boundary_safe; then
        return 125
    fi
    (
        observer_exec_without_sensitive_fds_except "${keep_fd}" "$@"
    )
}

observer_collision_prelaunch_child_keep_fd()
{
    local keep_fd="$1"
    shift
    local status=0 had_errexit=0
    if ! observer_collision_prelaunch_child_boundary_safe; then
        return 125
    fi
    case "$-" in
        *e*) had_errexit=1; set +e ;;
    esac
    (
        observer_exec_without_sensitive_fds_except "${keep_fd}" "$@"
    ) >/dev/null 2>&1
    status="$?"
    if [[ "${had_errexit}" == 1 ]]; then
        set -e
    fi
    return "${status}"
}

observer_collision_prelaunch_child_capture_keep_fds()
{
    local keep_fds="$1"
    shift
    if ! observer_collision_prelaunch_child_boundary_safe; then
        return 125
    fi
    (
        observer_exec_without_sensitive_fds_except_many "${keep_fds}" "$@"
    )
}

observer_collision_prelaunch_run_verified_profile()
{
    local source_path="$1" expected_hash="$2"
    shift 2
    local profile_env=()
    if declare -p proton_env >/dev/null 2>&1; then
        profile_env=( "${proton_env[@]}" )
    fi
    local protocol_output protocol_read_status=0 protocol_wait_status=0
    local protocol_had_output=0
    local expected_positive_marker="profile-status=profile-attested"
    local protocol_fd protocol_pid
    if [[ "$#" == 1 && "$1" == --verify-only ]]; then
        expected_positive_marker="profile-status=attested"
    fi
    coproc OBSERVER_COLLISION_PROFILE_PROCESS {
        exec {profile_diagnostic_fd}>&1
        # The selected LAND/collision profile environment is deliberately
        # hermetic and begins with `env -i`.  An assignment outside that
        # command would be discarded before the authenticated attestor runs,
        # making a valid child appear to have no protocol marker.  Export the
        # fallback for legacy/non-hermetic callers, and inject the same exact
        # bounded descriptor into env -i callers so the attestor can consume
        # and close it before any Proton exec.
        export OGC_PROFILE_DIAGNOSTIC_FD="${profile_diagnostic_fd}"
        if [[ "${#profile_env[@]}" -ge 2 &&
            ( "${profile_env[0]}" == env ||
              "${profile_env[0]}" == /usr/bin/env ) &&
            "${profile_env[1]}" == -i ]]; then
            profile_env+=("OGC_PROFILE_DIAGNOSTIC_FD=${profile_diagnostic_fd}")
        fi
        profile_child_status=0
        set +e
        observer_collision_prelaunch_child_capture_keep_fd \
            "${profile_diagnostic_fd}" "${profile_env[@]}" python3 - \
            "${source_path}" "${expected_hash}" "$@" \
            1>/dev/null 2>/dev/null <<'PY'
import hashlib
import os
import stat
import sys

MAX_BYTES = 4 * 1024 * 1024
MAX_ARGC = 64
MAX_ARG_BYTES = 4096
MAX_TOTAL_ARG_BYTES = 65536
DIAGNOSTIC_MAX_BYTES = 512
DIAGNOSTIC_CATEGORIES = {
    "attested", "profile-attested", "source-path-refused", "source-open-refused",
    "source-identity-refused", "source-hash-refused", "selected-profile-refused",
    "loader-compile-refused", "command-status-unavailable",
}
def diagnostic(category):
    if category not in DIAGNOSTIC_CATEGORIES:
        return
    value = os.environ.pop("OGC_PROFILE_DIAGNOSTIC_FD", "")
    if not value.isdigit() or not (3 <= int(value) <= 1048575):
        return
    fd = int(value)
    payload = ("profile-status=" + category + "\n").encode("ascii")
    if len(payload) > DIAGNOSTIC_MAX_BYTES:
        return
    try:
        os.set_inheritable(fd, True)
        os.write(fd, payload)
    except OSError:
        pass
    finally:
        try:
            os.close(fd)
        except OSError:
            pass
path = sys.argv[1]
expected = sys.argv[2]
arguments = sys.argv[3:]
if (not os.path.isabs(path) or os.path.realpath(path) != path or
        len(arguments) > MAX_ARGC or
        any(len(item.encode("utf-8")) > MAX_ARG_BYTES for item in arguments) or
        sum(len(item.encode("utf-8")) for item in arguments) > MAX_TOTAL_ARG_BYTES):
    diagnostic("source-path-refused")
    raise SystemExit(125)
if (len(expected) != 64 or
        any(character not in "0123456789abcdef" for character in expected)):
    diagnostic("source-hash-refused")
    raise SystemExit(125)
try:
    path_before = os.lstat(path)
except OSError:
    diagnostic("source-path-refused")
    raise SystemExit(125)
if (stat.S_ISLNK(path_before.st_mode) or not stat.S_ISREG(path_before.st_mode) or
        path_before.st_size < 1 or path_before.st_size > MAX_BYTES):
    diagnostic("source-identity-refused")
    raise SystemExit(125)
try:
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
except OSError:
    diagnostic("source-open-refused")
    raise SystemExit(125)
try:
    before = os.fstat(fd)
    if (before.st_dev, before.st_ino, before.st_mode, before.st_size) != (
            path_before.st_dev, path_before.st_ino, path_before.st_mode,
            path_before.st_size):
        diagnostic("source-identity-refused")
        raise SystemExit(125)
    os.lseek(fd, 0, os.SEEK_SET)
    digest = hashlib.sha256()
    chunks = []
    remaining = before.st_size
    while remaining:
        chunk = os.read(fd, min(65536, remaining))
        if not chunk:
            diagnostic("source-hash-refused")
            raise SystemExit(125)
        digest.update(chunk)
        chunks.append(chunk)
        remaining -= len(chunk)
    after = os.fstat(fd)
    path_after = os.lstat(path)
    if ((after.st_dev, after.st_ino, after.st_mode, after.st_size) !=
            (before.st_dev, before.st_ino, before.st_mode, before.st_size) or
            stat.S_ISLNK(path_after.st_mode) or
            (path_after.st_dev, path_after.st_ino, path_after.st_mode,
             path_after.st_size) != (before.st_dev, before.st_ino,
                                     before.st_mode, before.st_size)):
        diagnostic("source-identity-refused")
        raise SystemExit(125)
    if digest.hexdigest() != expected:
        diagnostic("source-hash-refused")
        raise SystemExit(125)
finally:
    os.close(fd)
namespace = {"__name__": "__main__", "__file__": path}
sys.argv = [path, *arguments]
# The attestor may temporarily make this descriptor inheritable only while
# writing its fixed status line.  CLOEXEC here guarantees that an unexpected
# or older profile source cannot carry the diagnostic pipe into Proton.
diagnostic_fd_value = os.environ.get("OGC_PROFILE_DIAGNOSTIC_FD", "")
if diagnostic_fd_value.isdigit():
    diagnostic_fd = int(diagnostic_fd_value)
    if 3 <= diagnostic_fd <= 1048575:
        try:
            os.set_inheritable(diagnostic_fd, False)
        except OSError:
            pass
try:
    code = compile(b"".join(chunks), path, "exec")
except (SyntaxError, ValueError, TypeError):
    diagnostic("loader-compile-refused")
    raise SystemExit(125)
exec(code, namespace)
PY
        profile_child_status="$?"
        exec {profile_diagnostic_fd}>&-
        exit "${profile_child_status}"
    }
    protocol_fd="${OBSERVER_COLLISION_PROFILE_PROCESS[0]}"
    protocol_pid="${OBSERVER_COLLISION_PROFILE_PROCESS_PID}"
    IFS= read -r -N 513 protocol_output <&"${protocol_fd}" ||
        protocol_read_status="$?"
    exec {protocol_fd}<&-
    wait "${protocol_pid}" || protocol_wait_status="$?"
    [[ -n "${protocol_output}" ]] && protocol_had_output=1
    OBSERVER_COLLISION_PROFILE_PROTOCOL=""
    OBSERVER_COLLISION_PROFILE_ATTESTED=0
    case "${protocol_output}" in
        "${expected_positive_marker}"$'\n')
            OBSERVER_COLLISION_PROFILE_PROTOCOL="${expected_positive_marker}"
            OBSERVER_COLLISION_PROFILE_ATTESTED=1
            ;;
        profile-status=source-path-refused$'\n'|\
        profile-status=source-open-refused$'\n'|\
        profile-status=source-identity-refused$'\n'|\
        profile-status=source-hash-refused$'\n'|\
        profile-status=selected-profile-refused$'\n'|\
        profile-status=loader-compile-refused$'\n'|\
        profile-status=command-status-unavailable$'\n')
            OBSERVER_COLLISION_PROFILE_PROTOCOL="${protocol_output%$'\n'}"
            ;;
        *)
            OBSERVER_COLLISION_PROFILE_PROTOCOL=""
            ;;
    esac
    if [[ "${protocol_wait_status}" != 0 ]]; then
        if [[ "${OBSERVER_COLLISION_PROFILE_ATTESTED}" != 1 ]]; then
            if [[ -z "${OBSERVER_COLLISION_PROFILE_PROTOCOL}" ]]; then
                OBSERVER_COLLISION_PROFILE_PROTOCOL="profile-status=profile-status-unavailable"
            fi
            return 125
        fi
        return "${protocol_wait_status}"
    fi
    # A configured diagnostic pipe is a mandatory proof channel.  An empty,
    # malformed, duplicated, oversized, or mode-mismatched payload can never
    # authorize prefix success or a registry result, even when the child
    # itself returned zero.
    if [[ "${OBSERVER_COLLISION_PROFILE_ATTESTED}" != 1 ]]; then
        if [[ -z "${OBSERVER_COLLISION_PROFILE_PROTOCOL}" ]]; then
            OBSERVER_COLLISION_PROFILE_PROTOCOL="profile-status=profile-status-unavailable"
        fi
        return 125
    fi
    if [[ "${OBSERVER_COLLISION_PROFILE_PROTOCOL:-}" == \
        profile-status=command-status-unavailable ]]; then
        return 125
    fi
    return 0
}

observer_collision_prelaunch_run_verified_transport()
{
    local source_path="$1" expected_hash="$2" keep_fds="$3"
    shift 3
    observer_collision_prelaunch_child_capture_keep_fds "${keep_fds}" \
        "${proton_env[@]}" python3 - "${source_path}" "${expected_hash}" "$@" <<'PY'
import hashlib
import os
import stat
import sys

MAX_BYTES = 4 * 1024 * 1024
MAX_ARGC = 64
MAX_ARG_BYTES = 4096
MAX_TOTAL_ARG_BYTES = 65536
path = sys.argv[1]
expected = sys.argv[2]
arguments = sys.argv[3:]
if (not os.path.isabs(path) or os.path.realpath(path) != path or
        len(expected) != 64 or any(character not in "0123456789abcdef" for character in expected) or
        len(arguments) > MAX_ARGC or
        any(len(item.encode("utf-8")) > MAX_ARG_BYTES for item in arguments) or
        sum(len(item.encode("utf-8")) for item in arguments) > MAX_TOTAL_ARG_BYTES):
    raise SystemExit(125)
path_before = os.lstat(path)
if (stat.S_ISLNK(path_before.st_mode) or not stat.S_ISREG(path_before.st_mode) or
        path_before.st_size < 1 or path_before.st_size > MAX_BYTES):
    raise SystemExit(125)
fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
try:
    before = os.fstat(fd)
    if (before.st_dev, before.st_ino, before.st_mode, before.st_size) != (
            path_before.st_dev, path_before.st_ino, path_before.st_mode,
            path_before.st_size):
        raise SystemExit(125)
    os.lseek(fd, 0, os.SEEK_SET)
    digest = hashlib.sha256()
    chunks = []
    remaining = before.st_size
    while remaining:
        chunk = os.read(fd, min(65536, remaining))
        if not chunk:
            raise SystemExit(125)
        digest.update(chunk)
        chunks.append(chunk)
        remaining -= len(chunk)
    after = os.fstat(fd)
    path_after = os.lstat(path)
    if (digest.hexdigest() != expected or
            (after.st_dev, after.st_ino, after.st_mode, after.st_size) !=
            (before.st_dev, before.st_ino, before.st_mode, before.st_size) or
            stat.S_ISLNK(path_after.st_mode) or
            (path_after.st_dev, path_after.st_ino, path_after.st_mode,
             path_after.st_size) != (before.st_dev, before.st_ino,
                                     before.st_mode, before.st_size)):
        raise SystemExit(125)
finally:
    os.close(fd)
namespace = {"__name__": "__main__", "__file__": path}
sys.argv = [path, *arguments]
exec(compile(b"".join(chunks), path, "exec"), namespace)
PY
}

observer_collision_prelaunch_attest_registry_tools()
{
    for input in "${registry_transport_tool:-}" "${registry_query_validator:-}"; do
        [[ -n "${input}" && -f "${input}" && ! -L "${input}" ]] || return 1
        [[ "$(realpath -e -- "${input}" 2>/dev/null || true)" == "${input}" ]] || return 1
    done
    return 0
}

observer_collision_prelaunch_profile_attestor()
{
    observer_collision_prelaunch_run_verified_profile \
        "${profile_attestor:-${proton_bin}}" \
        "${expected_profile_attestor_sha256}" "$@"
}

observer_collision_prelaunch_profile_failure_reason()
{
    case "${OBSERVER_COLLISION_PROFILE_PROTOCOL:-}" in
        profile-status=source-path-refused|\
        profile-status=source-open-refused|\
        profile-status=source-identity-refused|\
        profile-status=source-hash-refused|\
        profile-status=selected-profile-refused|\
        profile-status=loader-compile-refused|\
        profile-status=command-status-unavailable)
            printf '%s\n' "${OBSERVER_COLLISION_PROFILE_PROTOCOL#profile-status=}"
            return 0
            ;;
        profile-status=profile-status-unavailable)
            printf '%s\n' child-status-unavailable
            return 0
            ;;
    esac
    return 1
}

observer_collision_prelaunch_hold_prefix_fd()
{
    if [[ -n "${prefix_directory_fd:-}" ]]; then
        if [[ ! "${prefix_directory_fd}" =~ ^[1-9][0-9]*$ ||
            ! -e "/proc/self/fd/${prefix_directory_fd}" ]]; then
            return 1
        fi
    else
        if [[ -L "${prefix_pfx:-}" || ! -d "${prefix_pfx:-}" ]]; then
            return 1
        fi
        exec {prefix_directory_fd}<"${prefix_pfx}"
        observer_register_sensitive_fd "${prefix_directory_fd}" || return 1
    fi
    prefix_directory_device="$(stat -Lc '%d' "/proc/self/fd/${prefix_directory_fd}" 2>/dev/null || true)"
    prefix_directory_inode="$(stat -Lc '%i' "/proc/self/fd/${prefix_directory_fd}" 2>/dev/null || true)"
    if [[ ! "${prefix_directory_device}" =~ ^[0-9]+$ ||
        ! "${prefix_directory_inode}" =~ ^[1-9][0-9]*$ ]]; then
        return 1
    fi
    export prefix_directory_fd prefix_directory_device prefix_directory_inode
    return 0
}

observer_collision_prelaunch_query_registry()
{
    local transport_output transport_status result child_status validator_status
    local protocol_fd protocol_pid protocol_read_status protocol_wait_status
    local transport_args=()
    if ! observer_collision_prelaunch_hold_prefix_fd; then
        return 125
    fi
    if ! observer_collision_prelaunch_attest_registry_tools; then
        OBSERVER_COLLISION_QUERY_RESULT=transport
        return 125
    fi
    transport_args=(
        --validator-sha256 "${expected_registry_validator_sha256}"
        --profile-attestor-sha256 "${expected_profile_attestor_sha256}"
    )
    if declare -p registry_transport_timeout_args >/dev/null 2>&1; then
        transport_args+=( "${registry_transport_timeout_args[@]}" )
    fi
    transport_output=""
    protocol_read_status=0
    protocol_wait_status=0
    coproc OBSERVER_COLLISION_TRANSPORT_PROCESS {
        observer_collision_prelaunch_run_verified_transport \
            "${registry_transport_tool}" "${expected_registry_transport_sha256}" \
            "${prefix_directory_fd}" "${prefix_directory_fd}" \
            "${prefix_directory_device}" "${prefix_directory_inode}" \
            "${profile_attestor:-${proton_bin}}" "${registry_query_validator}" \
            "${windows_overlay}" "${transport_args[@]}"
    }
    protocol_fd="${OBSERVER_COLLISION_TRANSPORT_PROCESS[0]}"
    protocol_pid="${OBSERVER_COLLISION_TRANSPORT_PROCESS_PID}"
    IFS= read -r -N 513 transport_output <&"${protocol_fd}" ||
        protocol_read_status="$?"
    exec {protocol_fd}<&-
    wait "${protocol_pid}" || protocol_wait_status="$?"
    [[ "${protocol_read_status}" == 0 || -n "${transport_output}" ]] ||
        transport_output=""
    transport_status="${protocol_wait_status}"
    OBSERVER_COLLISION_QUERY_CHILD_STATUS=125
    OBSERVER_COLLISION_QUERY_VALIDATOR_STATUS=125
    OBSERVER_COLLISION_QUERY_RESULT=transport
    if [[ "${transport_status}" != 0 ]]; then
        return 125
    fi
    if [[ "${transport_status}" != 0 || "${#transport_output}" -gt 512 ]]; then
        return 125
    fi
    transport_output="${transport_output%$'\n'}"
    local protocol_re='^result=([a-z-]+);child_status=(null|[0-9]+);validator_status=(null|[0-9]+)$'
    if [[ ! "${transport_output}" =~ ${protocol_re} ]]; then
        return 125
    fi
    result="${BASH_REMATCH[1]}"
    child_status="${BASH_REMATCH[2]}"
    validator_status="${BASH_REMATCH[3]}"
    OBSERVER_COLLISION_QUERY_RESULT="${result}"
    OBSERVER_COLLISION_QUERY_CHILD_STATUS="${child_status}"
    OBSERVER_COLLISION_QUERY_VALIDATOR_STATUS="${validator_status}"
    case "${result}" in
        success) return 0 ;;
        validator) return 2 ;;
        child-nonzero) return 1 ;;
        child-timeout|child-status-unavailable|profile-status-unavailable|cleanup-failed) return 125 ;;
        transport) return 2 ;;
        profile-source-path-refused|profile-source-open-refused|\
        profile-source-identity-refused|profile-source-hash-refused|\
        profile-selected-profile-refused|profile-loader-compile-refused|\
        profile-command-status-unavailable)
            return 125
            ;;
        *) return 125 ;;
    esac
}

OBSERVER_COLLISION_STAGING_ROOT_ENUMERATION_STATUS=101
OBSERVER_COLLISION_STAGING_ROOT_LINK_STATUS=102
OBSERVER_COLLISION_STAGING_DATA_ENUMERATION_STATUS=103
OBSERVER_COLLISION_STAGING_DATA_LINK_STATUS=104
OBSERVER_COLLISION_STAGING_PLUGIN_COPY_STATUS=105
OBSERVER_COLLISION_STAGING_ADDRESS_LIBRARY_COPY_STATUS=106
OBSERVER_COLLISION_STAGING_IDENTITY_HASH_STATUS=107
OBSERVER_COLLISION_STAGING_SANITIZATION_STATUS=108
OBSERVER_COLLISION_STAGING_CONFIG_DIRECTORY_STATUS=109
OBSERVER_COLLISION_STAGING_LOG_RESET_STATUS=110
OBSERVER_COLLISION_STAGING_CONTROLLED_MODEL_COPY_STATUS=111

observer_collision_staging_reason_for_status()
{
    case "$1" in
        "${OBSERVER_COLLISION_STAGING_ROOT_ENUMERATION_STATUS}")
            printf '%s\n' staging-root-link-enumeration-failed ;;
        "${OBSERVER_COLLISION_STAGING_ROOT_LINK_STATUS}")
            printf '%s\n' staging-root-link-failed ;;
        "${OBSERVER_COLLISION_STAGING_DATA_ENUMERATION_STATUS}")
            printf '%s\n' staging-data-link-enumeration-failed ;;
        "${OBSERVER_COLLISION_STAGING_DATA_LINK_STATUS}")
            printf '%s\n' staging-data-link-failed ;;
        "${OBSERVER_COLLISION_STAGING_PLUGIN_COPY_STATUS}")
            printf '%s\n' staging-plugin-copy-failed ;;
        "${OBSERVER_COLLISION_STAGING_ADDRESS_LIBRARY_COPY_STATUS}")
            printf '%s\n' staging-address-library-copy-failed ;;
        "${OBSERVER_COLLISION_STAGING_IDENTITY_HASH_STATUS}")
            printf '%s\n' staging-staged-identity-hash-mismatch ;;
        "${OBSERVER_COLLISION_STAGING_SANITIZATION_STATUS}")
            printf '%s\n' staging-sanitization-failed ;;
        "${OBSERVER_COLLISION_STAGING_CONFIG_DIRECTORY_STATUS}")
            printf '%s\n' staging-config-directory-failed ;;
        "${OBSERVER_COLLISION_STAGING_LOG_RESET_STATUS}")
            printf '%s\n' staging-log-reset-failed ;;
        "${OBSERVER_COLLISION_STAGING_CONTROLLED_MODEL_COPY_STATUS}")
            printf '%s\n' staging-controlled-model-copy-failed ;;
        *) return 1 ;;
    esac
}

observer_collision_stage_copy_verified_file()
{
    local runtime_fd="$1" runtime_device="$2" runtime_inode="$3"
    local plugins_device="$4" plugins_inode="$5" source_path="$6"
    local expected_hash="$7" destination_name="$8"
    if [[ ! "${runtime_fd}" =~ ^[1-9][0-9]*$ ||
        ! "${runtime_device}" =~ ^[0-9]+$ ||
        ! "${runtime_inode}" =~ ^[1-9][0-9]*$ ||
        ! "${plugins_device}" =~ ^[0-9]+$ ||
        ! "${plugins_inode}" =~ ^[1-9][0-9]*$ ]]; then
        return 125
    fi
    # The staging parent has already closed every registered sensitive
    # descriptor except this held runtime-root FD.  Keep this copier inline
    # so no new pathname-authenticated tool or pin is introduced.
    python3 - "${runtime_fd}" "${runtime_device}" "${runtime_inode}" \
        "${plugins_device}" "${plugins_inode}" "${source_path}" \
        "${expected_hash}" "${destination_name}" <<'PY'
import hashlib
import os
import stat
import sys

MAX_SOURCE_BYTES = 64 * 1024 * 1024
READ_CHUNK = 1024 * 1024
DIRECTORY_FLAGS = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC
SOURCE_FLAGS = os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC
DESTINATION_FLAGS = (
    os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC
)


def bounded_decimal(value, *, inode=False):
    if not value.isdigit() or (inode and value == "0"):
        raise ValueError("bounded identity")
    result = int(value, 10)
    if result < 0 or result > 2**63 - 1:
        raise ValueError("bounded identity")
    return result


def directory_snapshot(fd):
    info = os.fstat(fd)
    if (not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or
            stat.S_IMODE(info.st_mode) & 0o022):
        raise ValueError("directory identity")
    return (info.st_dev, info.st_ino, info.st_mode, info.st_uid)


def verify_directory(fd, snapshot):
    if directory_snapshot(fd) != snapshot:
        raise ValueError("directory mutation")


def read_source(path, expected):
    if (not os.path.isabs(path) or os.path.realpath(path) != path or
            len(expected) != 64 or
            any(character not in "0123456789abcdef" for character in expected)):
        raise ValueError("source contract")
    path_before = os.lstat(path)
    if (stat.S_ISLNK(path_before.st_mode) or
            not stat.S_ISREG(path_before.st_mode) or
            path_before.st_size < 1 or path_before.st_size > MAX_SOURCE_BYTES):
        raise ValueError("source identity")
    source_fd = os.open(path, SOURCE_FLAGS)
    try:
        before = os.fstat(source_fd)
        if ((before.st_dev, before.st_ino, before.st_mode, before.st_size) !=
                (path_before.st_dev, path_before.st_ino, path_before.st_mode,
                 path_before.st_size)):
            raise ValueError("source identity")
        digest = hashlib.sha256()
        chunks = []
        remaining = before.st_size
        while remaining:
            chunk = os.read(source_fd, min(READ_CHUNK, remaining))
            if not chunk:
                raise ValueError("source short read")
            chunks.append(chunk)
            digest.update(chunk)
            remaining -= len(chunk)
        after = os.fstat(source_fd)
        path_after = os.lstat(path)
        if ((after.st_dev, after.st_ino, after.st_mode, after.st_size) !=
                (before.st_dev, before.st_ino, before.st_mode, before.st_size) or
                stat.S_ISLNK(path_after.st_mode) or
                (path_after.st_dev, path_after.st_ino, path_after.st_mode,
                 path_after.st_size) != (before.st_dev, before.st_ino,
                                         before.st_mode, before.st_size) or
                digest.hexdigest() != expected):
            raise ValueError("source mutation or hash")
        return b"".join(chunks)
    finally:
        os.close(source_fd)


def copy_verified(runtime_fd, runtime_identity, plugins_identity, source, expected,
                  destination):
    if (not destination or "/" in destination or destination in {".", ".."}):
        raise ValueError("destination contract")
    runtime_snapshot = directory_snapshot(runtime_fd)
    if runtime_snapshot[:2] != runtime_identity:
        raise ValueError("runtime identity")
    game_fd = data_fd = skse_fd = plugins_fd = None
    destination_fd = None
    readback_fd = None
    try:
        for value in os.environ.get("OBSERVER_SENSITIVE_FDS", "").split():
            if value.isdigit() and int(value) != runtime_fd and os.path.exists(
                    "/proc/self/fd/" + value):
                raise ValueError("sensitive descriptor leak")
        game_fd = os.open("game-overlay", DIRECTORY_FLAGS, dir_fd=runtime_fd)
        game_snapshot = directory_snapshot(game_fd)
        data_fd = os.open("Data", DIRECTORY_FLAGS, dir_fd=game_fd)
        data_snapshot = directory_snapshot(data_fd)
        skse_fd = os.open("SKSE", DIRECTORY_FLAGS, dir_fd=data_fd)
        skse_snapshot = directory_snapshot(skse_fd)
        plugins_fd = os.open("Plugins", DIRECTORY_FLAGS, dir_fd=skse_fd)
        plugins_snapshot = directory_snapshot(plugins_fd)
        if plugins_snapshot[:2] != plugins_identity:
            raise ValueError("plugins identity")
        source_bytes = read_source(source, expected)
        verify_directory(runtime_fd, runtime_snapshot)
        verify_directory(game_fd, game_snapshot)
        verify_directory(data_fd, data_snapshot)
        verify_directory(skse_fd, skse_snapshot)
        verify_directory(plugins_fd, plugins_snapshot)
        destination_fd = os.open(
            destination, DESTINATION_FLAGS, 0o600, dir_fd=plugins_fd
        )
        destination_identity = None
        while destination_identity is None:
            info = os.fstat(destination_fd)
            if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
                    stat.S_IMODE(info.st_mode) != 0o600 or info.st_size != 0):
                raise ValueError("destination identity")
            destination_identity = (info.st_dev, info.st_ino)
        offset = 0
        while offset < len(source_bytes):
            count = os.write(destination_fd, source_bytes[offset:])
            if count <= 0:
                raise ValueError("destination short write")
            offset += count
        os.fsync(destination_fd)
        os.close(destination_fd)
        destination_fd = None
        readback_fd = os.open(
            destination, SOURCE_FLAGS, dir_fd=plugins_fd
        )
        readback = bytearray()
        while len(readback) < len(source_bytes):
            chunk = os.read(readback_fd, min(READ_CHUNK, len(source_bytes) - len(readback)))
            if not chunk:
                raise ValueError("destination short read")
            readback.extend(chunk)
        info = os.fstat(readback_fd)
        if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
                stat.S_IMODE(info.st_mode) != 0o600 or
                info.st_size != len(source_bytes) or
                hashlib.sha256(readback).hexdigest() != expected or
                bytes(readback) != source_bytes or
                (info.st_dev, info.st_ino) != destination_identity):
            raise ValueError("destination identity or hash")
        os.close(readback_fd)
        readback_fd = None
        entry = os.stat(destination, dir_fd=plugins_fd, follow_symlinks=False)
        if (not stat.S_ISREG(entry.st_mode) or entry.st_uid != os.getuid() or
                stat.S_IMODE(entry.st_mode) != 0o600 or
                (entry.st_dev, entry.st_ino) != destination_identity or
                entry.st_size != len(source_bytes)):
            raise ValueError("destination entry identity")
        os.fsync(plugins_fd)
        entry_after_sync = os.stat(destination, dir_fd=plugins_fd, follow_symlinks=False)
        if ((entry_after_sync.st_dev, entry_after_sync.st_ino) != destination_identity or
                not stat.S_ISREG(entry_after_sync.st_mode) or
                stat.S_IMODE(entry_after_sync.st_mode) != 0o600):
            raise ValueError("destination entry mutation")
        verify_directory(runtime_fd, runtime_snapshot)
        verify_directory(game_fd, game_snapshot)
        verify_directory(data_fd, data_snapshot)
        verify_directory(skse_fd, skse_snapshot)
        verify_directory(plugins_fd, plugins_snapshot)
    finally:
        for fd in (destination_fd, readback_fd, plugins_fd, skse_fd, data_fd, game_fd):
            if fd is not None:
                try:
                    os.close(fd)
                except OSError:
                    pass


try:
    runtime_fd = bounded_decimal(sys.argv[1])
    if runtime_fd < 3:
        raise ValueError("runtime descriptor")
    runtime_device = bounded_decimal(sys.argv[2])
    runtime_inode = bounded_decimal(sys.argv[3], inode=True)
    plugins_device = bounded_decimal(sys.argv[4])
    plugins_inode = bounded_decimal(sys.argv[5], inode=True)
    runtime_identity = (runtime_device, runtime_inode)
    plugins_identity = (plugins_device, plugins_inode)
    copy_verified(runtime_fd, runtime_identity, plugins_identity, sys.argv[6],
                  sys.argv[7], sys.argv[8])
except (OSError, ValueError, IndexError):
    raise SystemExit(1)
PY
}

observer_collision_stage_transaction()
{
    local runtime_fd="$1" runtime_device="$2" runtime_inode="$3"
    local prefix_fd="$4" prefix_device="$5" prefix_inode="$6"
    local source_game_path="$7" plugin_source_path="$8" plugin_hash="$9"
    local address_source_path="${10}" address_hash="${11}"
    local config_ini_path="${12}" config_prefs_path="${13}"
    if [[ ! "${runtime_fd}" =~ ^[1-9][0-9]*$ ||
        ! "${runtime_device}" =~ ^[0-9]+$ ||
        ! "${runtime_inode}" =~ ^[1-9][0-9]*$ ||
        ! "${prefix_fd}" =~ ^[1-9][0-9]*$ ||
        ! "${prefix_device}" =~ ^[0-9]+$ ||
        ! "${prefix_inode}" =~ ^[1-9][0-9]*$ ]]; then
        return 125
    fi
    # This is the single bounded mutation transaction for full-mode setup.
    # Only the held runtime and prefix descriptors are retained by its caller;
    # every overlay/prefix component below is opened relative to one of them.
    python3 - "${runtime_fd}" "${runtime_device}" "${runtime_inode}" \
        "${prefix_fd}" "${prefix_device}" "${prefix_inode}" \
        "${source_game_path}" "${plugin_source_path}" "${plugin_hash}" \
        "${address_source_path}" "${address_hash}" "${config_ini_path}" \
        "${config_prefs_path}" <<'PY'
import hashlib
import os
import stat
import sys

MAX_BYTES = 64 * 1024 * 1024
READ_CHUNK = 1024 * 1024
DIRECTORY_FLAGS = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC
SOURCE_FLAGS = os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC
DESTINATION_FLAGS = (
    os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC
)

ROOT_ENUMERATION = 101
ROOT_LINK = 102
DATA_ENUMERATION = 103
DATA_LINK = 104
PLUGIN_COPY = 105
ADDRESS_COPY = 106
IDENTITY = 107
SANITIZATION = 108
CONFIG = 109
LOG_RESET = 110


class StageFailure(Exception):
    def __init__(self, status):
        super().__init__()
        self.status = status


def fail(status):
    raise StageFailure(status)


def decimal(value, inode=False):
    if not value.isdigit() or (inode and value == "0"):
        raise ValueError()
    result = int(value, 10)
    if result < 0 or result > 2**63 - 1:
        raise ValueError()
    return result


def directory_snapshot(fd):
    info = os.fstat(fd)
    if (not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or
            stat.S_IMODE(info.st_mode) & 0o022):
        raise ValueError()
    return (info.st_dev, info.st_ino, info.st_mode, info.st_uid)


tracked = {}


def track(name, fd):
    try:
        tracked[name] = (fd, directory_snapshot(fd))
    except (OSError, ValueError):
        raise
    return fd


def verify_all():
    for fd, expected in tracked.values():
        if directory_snapshot(fd) != expected:
            raise ValueError()


def open_directory(parent_fd, name, status, create=False):
    try:
        if create:
            try:
                os.mkdir(name, 0o700, dir_fd=parent_fd)
            except FileExistsError:
                pass
        fd = os.open(name, DIRECTORY_FLAGS, dir_fd=parent_fd)
        track(name + str(len(tracked)), fd)
        return fd
    except (OSError, ValueError):
        fail(status)


def canonical_path(path, status):
    if (not os.path.isabs(path) or "\x00" in path or
            os.path.realpath(path) != path):
        fail(status)
    return path


def read_regular(path, expected, status):
    canonical_path(path, status)
    try:
        path_before = os.lstat(path)
        if (stat.S_ISLNK(path_before.st_mode) or
                not stat.S_ISREG(path_before.st_mode) or
                path_before.st_uid != os.getuid() or
                path_before.st_size < 1 or path_before.st_size > MAX_BYTES):
            fail(status)
        fd = os.open(path, SOURCE_FLAGS)
        try:
            before = os.fstat(fd)
            if ((before.st_dev, before.st_ino, before.st_mode, before.st_size) !=
                    (path_before.st_dev, path_before.st_ino, path_before.st_mode,
                     path_before.st_size)):
                fail(status)
            digest = hashlib.sha256()
            chunks = []
            remaining = before.st_size
            while remaining:
                chunk = os.read(fd, min(READ_CHUNK, remaining))
                if not chunk:
                    fail(status)
                chunks.append(chunk)
                digest.update(chunk)
                remaining -= len(chunk)
            after = os.fstat(fd)
            path_after = os.lstat(path)
            if ((after.st_dev, after.st_ino, after.st_mode, after.st_size) !=
                    (before.st_dev, before.st_ino, before.st_mode, before.st_size) or
                    stat.S_ISLNK(path_after.st_mode) or
                    (path_after.st_dev, path_after.st_ino, path_after.st_mode,
                     path_after.st_size) != (before.st_dev, before.st_ino,
                                             before.st_mode, before.st_size) or
                    (expected is not None and digest.hexdigest() != expected)):
                fail(status)
            return b"".join(chunks)
        finally:
            os.close(fd)
    except StageFailure:
        raise
    except (OSError, ValueError):
        fail(status)


def source_entry_state(fd, name, status):
    try:
        info = os.stat(name, dir_fd=fd, follow_symlinks=False)
    except OSError:
        fail(status)
    if stat.S_ISLNK(info.st_mode):
        return None
    return (info.st_dev, info.st_ino, info.st_mode, info.st_size)


def source_entries(fd, skipped, status):
    try:
        with os.scandir(fd) as scan:
            entries = []
            for entry in scan:
                if entry.name in skipped:
                    continue
                state = source_entry_state(fd, entry.name, status)
                if state is not None:
                    entries.append((entry.name, state))
            return sorted(entries)
    except StageFailure:
        raise
    except OSError:
        fail(status)


def require_absent(parent_fd, name):
    try:
        os.stat(name, dir_fd=parent_fd, follow_symlinks=False)
    except FileNotFoundError:
        return
    except OSError:
        fail(SANITIZATION)
    fail(SANITIZATION)


def create_link(source_fd, source_root, entry, state, destination_fd, status):
    name = entry
    target = source_root + "/" + name
    verify_all()
    current = source_entry_state(source_fd, name, status)
    if current != state:
        fail(status)
    try:
        os.stat(name, dir_fd=destination_fd, follow_symlinks=False)
    except FileNotFoundError:
        pass
    except OSError:
        fail(status)
    else:
        fail(status)
    try:
        os.symlink(target, name, dir_fd=destination_fd)
        made = os.lstat(name, dir_fd=destination_fd)
        if (not stat.S_ISLNK(made.st_mode) or
                os.readlink(name, dir_fd=destination_fd) != target):
            fail(status)
        os.fsync(destination_fd)
    except StageFailure:
        raise
    except OSError:
        fail(status)
    verify_all()


def copy_verified(source_path, expected, destination_fd, destination_name, status):
    source_bytes = read_regular(source_path, expected, status)
    verify_all()
    destination = None
    readback = None
    try:
        destination = os.open(
            destination_name, DESTINATION_FLAGS, 0o600, dir_fd=destination_fd
        )
        info = os.fstat(destination)
        if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
                stat.S_IMODE(info.st_mode) != 0o600 or info.st_size != 0):
            fail(status)
        destination_identity = (info.st_dev, info.st_ino)
        offset = 0
        while offset < len(source_bytes):
            count = os.write(destination, source_bytes[offset:])
            if count <= 0:
                fail(status)
            offset += count
        os.fsync(destination)
        os.close(destination)
        destination = None
        readback = os.open(destination_name, SOURCE_FLAGS, dir_fd=destination_fd)
        result = bytearray()
        while len(result) < len(source_bytes):
            chunk = os.read(readback, min(READ_CHUNK, len(source_bytes) - len(result)))
            if not chunk:
                fail(status)
            result.extend(chunk)
        info = os.fstat(readback)
        if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
                stat.S_IMODE(info.st_mode) != 0o600 or
                info.st_size != len(source_bytes) or
                (info.st_dev, info.st_ino) != destination_identity or
                bytes(result) != source_bytes or
                hashlib.sha256(result).hexdigest() != expected):
            fail(status)
        os.close(readback)
        readback = None
        entry = os.stat(destination_name, dir_fd=destination_fd,
                        follow_symlinks=False)
        if (not stat.S_ISREG(entry.st_mode) or entry.st_uid != os.getuid() or
                stat.S_IMODE(entry.st_mode) != 0o600 or
                (entry.st_dev, entry.st_ino) != destination_identity or
                entry.st_size != len(source_bytes)):
            fail(status)
        os.fsync(destination_fd)
        entry = os.stat(destination_name, dir_fd=destination_fd,
                        follow_symlinks=False)
        if ((entry.st_dev, entry.st_ino) != destination_identity or
                not stat.S_ISREG(entry.st_mode) or
                stat.S_IMODE(entry.st_mode) != 0o600):
            fail(status)
    except FileExistsError:
        fail(status)
    except StageFailure:
        raise
    except (OSError, ValueError):
        fail(status)
    finally:
        for fd in (destination, readback):
            if fd is not None:
                try:
                    os.close(fd)
                except OSError:
                    pass
    verify_all()


def reset_log(directory_fd):
    try:
        info = os.stat("GrassOracle.log", dir_fd=directory_fd,
                       follow_symlinks=False)
    except FileNotFoundError:
        return
    except OSError:
        fail(LOG_RESET)
    if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
            stat.S_IMODE(info.st_mode) & 0o022):
        fail(LOG_RESET)
    try:
        os.unlink("GrassOracle.log", dir_fd=directory_fd)
        os.fsync(directory_fd)
        os.stat("GrassOracle.log", dir_fd=directory_fd, follow_symlinks=False)
    except FileNotFoundError:
        return
    except OSError:
        fail(LOG_RESET)
    fail(LOG_RESET)


fds = []
try:
    runtime_fd = decimal(sys.argv[1])
    runtime_device = decimal(sys.argv[2])
    runtime_inode = decimal(sys.argv[3], inode=True)
    prefix_fd = decimal(sys.argv[4])
    prefix_device = decimal(sys.argv[5])
    prefix_inode = decimal(sys.argv[6], inode=True)
    source_game = canonical_path(sys.argv[7], ROOT_ENUMERATION)
    plugin_source = canonical_path(sys.argv[8], PLUGIN_COPY)
    plugin_hash = sys.argv[9]
    address_source = canonical_path(sys.argv[10], ADDRESS_COPY)
    address_hash = sys.argv[11]
    config_ini = canonical_path(sys.argv[12], CONFIG)
    config_prefs = canonical_path(sys.argv[13], CONFIG)
    if (len(plugin_hash) != 64 or any(c not in "0123456789abcdef" for c in plugin_hash) or
            len(address_hash) != 64 or any(c not in "0123456789abcdef" for c in address_hash)):
        raise ValueError()
    runtime_identity = (runtime_device, runtime_inode)
    prefix_identity = (prefix_device, prefix_inode)
    if (directory_snapshot(runtime_fd)[:2] != runtime_identity or
            directory_snapshot(prefix_fd)[:2] != prefix_identity):
        raise ValueError()
    sensitive = os.environ.get("OBSERVER_SENSITIVE_FDS", "").split()
    for value in sensitive:
        if value.isdigit() and int(value) not in {runtime_fd, prefix_fd} and os.path.exists(
                "/proc/self/fd/" + value):
            raise ValueError()

    try:
        source_root_fd = os.open(source_game, DIRECTORY_FLAGS)
    except OSError:
        fail(ROOT_ENUMERATION)
    fds.append(source_root_fd)
    try:
        source_data_fd = os.open("Data", DIRECTORY_FLAGS, dir_fd=source_root_fd)
    except OSError:
        os.close(source_root_fd)
        fds.pop()
        fail(DATA_ENUMERATION)
    fds.append(source_data_fd)
    track("source-root", source_root_fd)
    track("source-data", source_data_fd)

    try:
        game_fd = os.open("game-overlay", DIRECTORY_FLAGS, dir_fd=runtime_fd)
    except OSError:
        fail(ROOT_LINK)
    fds.append(game_fd)
    try:
        data_fd = os.open("Data", DIRECTORY_FLAGS, dir_fd=game_fd)
    except OSError:
        os.close(game_fd)
        fds.pop()
        fail(DATA_LINK)
    fds.append(data_fd)
    skse_fd = plugins_fd = None
    try:
        skse_fd = os.open("SKSE", DIRECTORY_FLAGS, dir_fd=data_fd)
        plugins_fd = os.open("Plugins", DIRECTORY_FLAGS, dir_fd=skse_fd)
    except OSError:
        for fd in (plugins_fd, skse_fd, data_fd, game_fd):
            if fd is not None:
                try:
                    os.close(fd)
                except OSError:
                    pass
        del fds[-2:]
        fail(PLUGIN_COPY)
    for name, fd in (("game", game_fd), ("data", data_fd), ("skse", skse_fd),
                     ("plugins", plugins_fd)):
        track(name, fd)
    fds.extend((skse_fd, plugins_fd))
    # Fresh-root construction must not need destructive sanitization.  These
    # names are forbidden before any link or copy is attempted.
    require_absent(game_fd, "PrecacheGrass.txt")
    require_absent(plugins_fd, "NGIO-NG.dll")
    require_absent(plugins_fd, "GrassControl.ini")
    root_entries = source_entries(
        source_root_fd,
        {"Data", "PrecacheGrass.txt", "d3dx9_42.dll", "d3dx9_42.log",
         "flowchartx64.dll", "Debug.log", "imgui.ini", "VFSIndexer.log",
         "VFSIndexer-requests.tsv", "vkd3d-proton.cache.write"},
        ROOT_ENUMERATION,
    )
    data_entries = source_entries(
        source_data_fd,
        {"SKSE", "Grass", "PrecacheGrass.txt", "NGIO-NG.dll", "GrassControl.ini"},
        DATA_ENUMERATION,
    )
    for name, state in root_entries:
        create_link(source_root_fd, source_game, name, state, game_fd, ROOT_LINK)
    for name, state in data_entries:
        create_link(source_data_fd, source_game + "/Data", name, state, data_fd, DATA_LINK)
    verify_all()
    try:
        os.mkdir("Grass", 0o700, dir_fd=data_fd)
        grass_fd = os.open("Grass", DIRECTORY_FLAGS, dir_fd=data_fd)
        track("grass", grass_fd)
        fds.append(grass_fd)
        os.fsync(data_fd)
    except (OSError, ValueError):
        fail(SANITIZATION)
    copy_verified(plugin_source, plugin_hash, plugins_fd, "GrassOracle.dll", PLUGIN_COPY)
    copy_verified(address_source, address_hash, plugins_fd,
                  "versionlib-1-6-1170-0.bin", ADDRESS_COPY)

    prefix_root = track("prefix", prefix_fd)
    drive_fd = open_directory(prefix_fd, "drive_c", CONFIG, create=True)
    users_fd = open_directory(drive_fd, "users", CONFIG, create=True)
    steamuser_fd = open_directory(users_fd, "steamuser", CONFIG, create=True)
    documents_fd = open_directory(steamuser_fd, "Documents", CONFIG, create=True)
    my_games_fd = open_directory(documents_fd, "My Games", CONFIG, create=True)
    special_fd = open_directory(my_games_fd, "Skyrim Special Edition", CONFIG, create=True)
    special_skse_fd = open_directory(special_fd, "SKSE", CONFIG, create=True)
    ini_root_fd = open_directory(my_games_fd, "Skyrim.INI", CONFIG, create=True)
    ini_skse_fd = open_directory(ini_root_fd, "SKSE", CONFIG, create=True)
    fds.extend((drive_fd, users_fd, steamuser_fd, documents_fd, my_games_fd,
                special_fd, special_skse_fd, ini_root_fd, ini_skse_fd))
    config_ini_hash = hashlib.sha256(
        read_regular(config_ini, None, CONFIG)
    ).hexdigest()
    config_prefs_hash = hashlib.sha256(
        read_regular(config_prefs, None, CONFIG)
    ).hexdigest()
    copy_verified(config_ini, config_ini_hash, special_fd, "Skyrim.ini", CONFIG)
    copy_verified(config_prefs, config_prefs_hash, special_fd, "SkyrimPrefs.ini", CONFIG)
    reset_log(ini_skse_fd)
    verify_all()
    for fd in (game_fd, data_fd, plugins_fd, special_fd, ini_skse_fd):
        os.fsync(fd)
except StageFailure as error:
    raise SystemExit(error.status)
except (OSError, ValueError, IndexError, TypeError):
    raise SystemExit(125)
finally:
    for fd in reversed(fds):
        try:
            os.close(fd)
        except OSError:
            pass
PY
}

observer_collision_stage_overlay()
(
    # Staging may touch private source names and command diagnostics.  The
    # parent receives only one bounded status code; no raw child stream is
    # retained or allowed to become a launch input.
    if [[ ! "${runtime_directory_fd:-}" =~ ^[1-9][0-9]*$ ||
        ! -e "/proc/self/fd/${runtime_directory_fd}" ]]; then
        exit 125
    fi
    if [[ ! "${prefix_directory_fd:-}" =~ ^[1-9][0-9]*$ ||
        ! -e "/proc/self/fd/${prefix_directory_fd}" ]]; then
        exit 125
    fi
    observer_close_sensitive_fds_except_many \
        "${runtime_directory_fd} ${prefix_directory_fd}" || exit 125
    set -e
    transaction_status=0
    observer_collision_stage_transaction \
        "${runtime_directory_fd}" "${runtime_directory_device}" \
        "${runtime_directory_inode}" "${prefix_directory_fd}" \
        "${prefix_directory_device}" "${prefix_directory_inode}" \
        "${source_game}" "${plugin_source}" "${plugin_source_hash_before}" \
        "${address_library_source}" "${actual_address_library_hash}" \
        "${project_root}/config/test/Skyrim.ini" \
        "${project_root}/config/test/SkyrimPrefs.ini" || transaction_status="$?"
    if [[ "${transaction_status}" != 0 ]]; then
        exit "${transaction_status}"
    fi
    if [[ -L "${overlay_plugin}" || ! -f "${overlay_plugin}" ||
        -L "${overlay_address_library}" || ! -f "${overlay_address_library}" ||
        "$(sha256sum "${overlay_plugin}" | cut -d' ' -f1)" != "${plugin_source_hash_before}" ||
        "$(sha256sum "${overlay_address_library}" | cut -d' ' -f1)" != "${actual_address_library_hash}" ]]; then
        exit "${OBSERVER_COLLISION_STAGING_IDENTITY_HASH_STATUS}"
    fi
) >/dev/null 2>&1

observer_collision_stage_controlled_model()
(
    if [[ "${controlled_trace_mode:-0}" != 1 &&
        "${controlled_model_stage_mode:-0}" != 1 ||
        ! "${runtime_directory_fd:-}" =~ ^[1-9][0-9]*$ ||
        ! -e "/proc/self/fd/${runtime_directory_fd}" ]]; then
        [[ "${controlled_trace_mode:-0}" == 0 &&
            "${controlled_model_stage_mode:-0}" == 0 ]]
        exit "$?"
    fi
    observer_close_sensitive_fds_except "${runtime_directory_fd}" || exit 125
    python3 - "${runtime_directory_fd}" "${runtime_directory_device}" \
        "${runtime_directory_inode}" "${controlled_trace_source}" \
        "${controlled_trace_hash}" <<'PY'
import hashlib
import os
import stat
import sys

DIRECTORY_FLAGS = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC
SOURCE_FLAGS = os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC
# This small controlled-model copier retains the destination descriptor for
# an exact post-write readback; O_RDWR avoids relying on a second pathname
# resolution while preserving exclusive/no-follow creation.
DESTINATION_FLAGS = os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC
MAX_BYTES = 64 * 1024 * 1024
TARGET = "treepineforest05.nif"

def identity(fd):
    info = os.fstat(fd)
    if (not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or
            stat.S_IMODE(info.st_mode) & 0o022):
        raise ValueError("directory identity")
    return (info.st_dev, info.st_ino, info.st_mode, info.st_uid)

def open_or_create(parent, name):
    try:
        os.mkdir(name, 0o700, dir_fd=parent)
    except FileExistsError:
        raise ValueError("controlled model directory already exists")
    return os.open(name, DIRECTORY_FLAGS, dir_fd=parent)

def read_source(path, expected):
    if (not os.path.isabs(path) or os.path.realpath(path) != path or
            len(expected) != 64 or any(c not in "0123456789abcdef" for c in expected)):
        raise ValueError("source contract")
    before = os.lstat(path)
    if (stat.S_ISLNK(before.st_mode) or not stat.S_ISREG(before.st_mode) or
            before.st_uid != os.getuid() or stat.S_IMODE(before.st_mode) & 0o022 or
            before.st_size < 1 or before.st_size > MAX_BYTES):
        raise ValueError("source identity")
    fd = os.open(path, SOURCE_FLAGS)
    try:
        held = os.fstat(fd)
        if (held.st_dev, held.st_ino, held.st_mode, held.st_uid, held.st_size) != (
                before.st_dev, before.st_ino, before.st_mode, before.st_uid,
                before.st_size):
            raise ValueError("source identity")
        data = bytearray()
        while len(data) < held.st_size:
            chunk = os.read(fd, min(1024 * 1024, held.st_size - len(data)))
            if not chunk:
                raise ValueError("source short read")
            data.extend(chunk)
        after = os.fstat(fd)
        path_after = os.lstat(path)
        if ((after.st_dev, after.st_ino, after.st_mode, after.st_uid, after.st_size) !=
                (held.st_dev, held.st_ino, held.st_mode, held.st_uid, held.st_size) or
                stat.S_ISLNK(path_after.st_mode) or
                (path_after.st_dev, path_after.st_ino, path_after.st_mode,
                 path_after.st_uid, path_after.st_size) !=
                (held.st_dev, held.st_ino, held.st_mode, held.st_uid, held.st_size) or
                hashlib.sha256(data).hexdigest() != expected):
            raise ValueError("source mutation or hash")
        return bytes(data)
    finally:
        os.close(fd)

runtime_fd = int(sys.argv[1])
runtime_identity = (int(sys.argv[2]), int(sys.argv[3]))
source = sys.argv[4]
expected = sys.argv[5]
runtime_info = identity(runtime_fd)
if runtime_info[:2] != runtime_identity:
    raise ValueError("runtime identity")
game_fd = data_fd = meshes_fd = landscape_fd = trees_fd = destination_fd = None
try:
    game_fd = os.open("game-overlay", DIRECTORY_FLAGS, dir_fd=runtime_fd)
    data_fd = os.open("Data", DIRECTORY_FLAGS, dir_fd=game_fd)
    try:
        os.stat("meshes", dir_fd=data_fd, follow_symlinks=False)
    except FileNotFoundError:
        pass
    else:
        raise ValueError("controlled model parent already exists")
    meshes_fd = open_or_create(data_fd, "meshes")
    landscape_fd = open_or_create(meshes_fd, "landscape")
    trees_fd = open_or_create(landscape_fd, "trees")
    payload = read_source(source, expected)
    destination_fd = os.open(TARGET, DESTINATION_FLAGS, 0o600, dir_fd=trees_fd)
    offset = 0
    while offset < len(payload):
        count = os.write(destination_fd, payload[offset:])
        if count <= 0:
            raise ValueError("destination write")
        offset += count
    os.fsync(destination_fd)
    info = os.fstat(destination_fd)
    if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
            stat.S_IMODE(info.st_mode) != 0o600 or info.st_size != len(payload) or
            hashlib.sha256(os.pread(destination_fd, len(payload), 0)).hexdigest() != expected):
        raise ValueError("destination identity or hash")
    os.fsync(trees_fd)
    os.fsync(landscape_fd)
    os.fsync(meshes_fd)
    os.fsync(data_fd)
    if identity(runtime_fd)[:2] != runtime_identity:
        raise ValueError("runtime mutation")
finally:
    for fd in (destination_fd, trees_fd, landscape_fd, meshes_fd, data_fd, game_fd):
        if fd is not None:
            try:
                os.close(fd)
            except OSError:
                pass
PY
) >/dev/null 2>&1

observer_collision_prelaunch_prefix_init()
{
    local child_status=0 reason
    if [[ ! -d "${prefix_pfx}" ]]; then
        # Keep the regular Proton `run` verb here: it performs the selected
        # profile's CompatData.setup_prefix() work before the later registry
        # and game verbs.  `runinprefix` deliberately skips that update path.
        # The explicit cmd switches disable AutoRun and make the exit status
        # independent of a stale ERRORLEVEL while remaining one argv value.
        observer_collision_prelaunch_profile_attestor \
            run cmd.exe /d /s /c 'exit /b 0' || child_status="$?"
        if [[ "${child_status}" != 0 ]]; then
            if reason="$(observer_collision_prelaunch_profile_failure_reason)"; then
                observer_collision_prelaunch_fail profile-attestation null "${reason}"
                return "$?"
            fi
            reason="child-nonzero"
            if [[ "${child_status}" == 125 ]]; then
                observer_collision_prelaunch_fail prefix-initialization \
                    null child-status-unavailable
            else
                observer_collision_prelaunch_fail prefix-initialization \
                    "${child_status}" "${reason}"
            fi
            return "$?"
        fi
    fi
    if [[ ! -d "${prefix_pfx}" || -L "${prefix_pfx}" ]]; then
        observer_collision_prelaunch_fail prefix-initialization 0 prefix-missing
        return "$?"
    fi
    return 0
}

observer_collision_prelaunch_registry_and_stage()
{
    local child_status=0 stage_status=0 reason
    if ! observer_collision_prelaunch_hold_prefix_fd; then
        observer_collision_prelaunch_fail registry-readback null \
            registry-readback-failed
        return "$?"
    fi
    observer_collision_prelaunch_profile_attestor \
        run reg.exe add \
        'HKLM\Software\Wow6432Node\Bethesda Softworks\Skyrim Special Edition' \
        /v 'installed path' /t REG_SZ /d "${windows_overlay}" /f || child_status="$?"
    if [[ "${child_status}" != 0 ]]; then
        if reason="$(observer_collision_prelaunch_profile_failure_reason)"; then
            observer_collision_prelaunch_fail profile-attestation null "${reason}"
            return "$?"
        fi
        reason="child-nonzero"
        if [[ "${child_status}" == 125 ]]; then
            observer_collision_prelaunch_fail registry-add \
                null child-status-unavailable
        else
            observer_collision_prelaunch_fail registry-add "${child_status}" \
                "${reason}"
        fi
        return "$?"
    fi

    child_status=0
    observer_collision_prelaunch_query_registry || child_status="$?"
    if [[ "${child_status}" != 0 ]]; then
        local validator_reason="registry-readback-failed"
        if [[ "${OBSERVER_COLLISION_QUERY_RESULT:-}" == cleanup-failed ]]; then
            observer_collision_prelaunch_fail registry-readback null \
                registry-query-transport-cleanup-failed
        elif [[ "${OBSERVER_COLLISION_QUERY_RESULT:-}" == child-timeout ]]; then
            observer_collision_prelaunch_fail registry-readback null child-timeout
        elif [[ "${OBSERVER_COLLISION_QUERY_RESULT:-}" == child-status-unavailable ||
            "${child_status}" == 125 ]]; then
            observer_collision_prelaunch_fail registry-readback \
                null child-status-unavailable
        elif [[ "${OBSERVER_COLLISION_QUERY_RESULT:-}" == transport ]]; then
            # No producer status exists when the transport itself failed.  Do
            # not forge a child-nonzero combination with a null status; the
            # writer must receive a truthful generic transport refusal.
            observer_collision_prelaunch_fail registry-readback null \
                registry-readback-failed
        elif [[ "${OBSERVER_COLLISION_QUERY_RESULT:-}" == profile-status-unavailable ]]; then
            observer_collision_prelaunch_fail profile-attestation null \
                child-status-unavailable
        elif [[ "${OBSERVER_COLLISION_QUERY_RESULT:-}" == profile-* ]]; then
            observer_collision_prelaunch_fail profile-attestation null \
                "${OBSERVER_COLLISION_QUERY_RESULT#profile-}"
        elif [[ "${OBSERVER_COLLISION_QUERY_VALIDATOR_STATUS:-125}" == 3 &&
            "${OBSERVER_COLLISION_QUERY_CHILD_STATUS:-125}" == 0 ]]; then
            observer_collision_prelaunch_fail registry-readback null \
                registry-query-empty
        elif [[ "${OBSERVER_COLLISION_QUERY_VALIDATOR_STATUS:-125}" == 9 &&
            ( "${OBSERVER_COLLISION_QUERY_CHILD_STATUS:-125}" == 0 ||
              "${OBSERVER_COLLISION_QUERY_CHILD_STATUS:-125}" == 141 ) ]]; then
            observer_collision_prelaunch_fail registry-readback null \
                registry-query-oversize
        elif [[ "${OBSERVER_COLLISION_QUERY_CHILD_STATUS:-125}" != 0 ]]; then
            observer_collision_prelaunch_fail registry-readback \
                "${OBSERVER_COLLISION_QUERY_CHILD_STATUS}" child-nonzero
        else
            case "${OBSERVER_COLLISION_QUERY_VALIDATOR_STATUS:-125}" in
                3) validator_reason="registry-query-empty" ;;
                4) validator_reason="registry-query-decode-format" ;;
                5) validator_reason="registry-query-row-count" ;;
                6) validator_reason="registry-query-name-type" ;;
                7) validator_reason="registry-query-value-mismatch" ;;
                8) validator_reason="registry-query-traversal" ;;
                9) validator_reason="registry-query-oversize" ;;
                *) validator_reason="registry-readback-failed" ;;
            esac
            observer_collision_prelaunch_fail registry-readback null \
                "${validator_reason}"
        fi
        return "$?"
    fi

    if [[ "${prelaunch_setup_only:-0}" == 1 ]]; then
        observer_collision_prelaunch_success registry-readback setup-only-complete
        return "$?"
    fi

    observer_collision_stage_overlay || stage_status="$?"
    if [[ "${stage_status}" == 0 &&
        ( "${controlled_trace_mode:-0}" == 1 ||
          "${controlled_model_stage_mode:-0}" == 1 ) ]]; then
        observer_collision_stage_controlled_model || stage_status="$?"
        if [[ "${stage_status}" == 0 ]]; then
            stage_status=0
        elif [[ "${stage_status}" == 125 ]]; then
            stage_status=125
        else
            stage_status="${OBSERVER_COLLISION_STAGING_CONTROLLED_MODEL_COPY_STATUS}"
        fi
    fi
    if [[ "${stage_status}" != 0 ]]; then
        if reason="$(observer_collision_staging_reason_for_status "${stage_status}")"; then
            observer_collision_prelaunch_fail staging-preconditions \
                null "${reason}"
        elif [[ "${stage_status}" == 125 ]]; then
            observer_collision_prelaunch_fail staging-preconditions \
                null child-status-unavailable
        else
            observer_collision_prelaunch_fail staging-preconditions "${stage_status}" \
                staging-preconditions-failed
        fi
        return "$?"
    fi
    observer_collision_prelaunch_success staging-preconditions setup-complete
}

observer_collision_prelaunch_setup()
{
    observer_collision_prelaunch_prefix_init || return "$?"
    observer_collision_prelaunch_registry_and_stage || return "$?"
}
