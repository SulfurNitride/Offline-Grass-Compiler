#!/usr/bin/env bash

# The isolated large-reference runner enters this helper before it creates a
# capture/runtime directory or invokes Proton.  A transient service is used as
# the host's proven equivalent to a scope: systemd 259 rejects --scope and
# --wait together, while --service-type=exec --wait --collect gives the same
# bounded foreground lifetime and KillMode=control-group containment.

# F-284B's descriptor mode accepts only an explicitly registered descriptor
# from this process.  The public v2-v7 paths retain their original canonical
# non-symlink checks when the opt-in mode is absent.
observer_f284b_held_fd_path_is_safe()
{
    local path="${1:-}" fd="${2:-}" identity="${3:-}" expected_size="${4:-}"
    local expected_sha="${5:-}" found=0 registered_fd token token_fd token_identity
    local token_size token_sha actual_size actual_sha
    [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 &&
        "${fd}" =~ ^[0-9]+$ && "${fd}" -ge 3 && "${fd}" -le 1048575 &&
        "${path}" == "/proc/self/fd/${fd}" &&
        "${identity}" =~ ^[0-9]+:[0-9]+:[0-9]+:[0-9]+$ ]] || return 1
    for registered_fd in ${F284B_HELD_FDS:-}; do
        [[ "${registered_fd}" == "${fd}" ]] && found=1
    done
    [[ "${found}" == 1 ]] || return 1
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

observer_f284b_admit_cgroup_helper()
{
    local helper="${1:-}"
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]]; then
        observer_f284b_held_fd_path_is_safe "${helper}" \
            "${F284B_CGROUP_SCOPE_PY_FD:-}" "${F284B_CGROUP_SCOPE_PY_IDENTITY:-}"
        return $?
    fi
    [[ -f "${helper}" && ! -L "${helper}" ]]
}

observer_scope_bootstrap()
{
    local script_path="$1"
    shift
    local marker="${OBSERVER_SCOPE_INNER:-}"
    local declared="${OBSERVER_SCOPE_UNIT:-}"
    local helper="${OBSERVER_CGROUP_SCOPE_PY:-$(dirname -- "${BASH_SOURCE[0]}")/observer-cgroup-scope.py}"
    local unit_pattern='^ogc-large-ref-merge-[0-9]{8}T[0-9]{6}Z-[0-9]+-[0-9]+\.service$'
    if ! observer_f284b_admit_cgroup_helper "${helper}"; then
        echo "observer cgroup validator is missing or symlinked" >&2
        return 1
    fi
    if [[ "${marker}" == 1 ]]; then
        if [[ -z "${declared}" ||
            ! "${declared}" =~ ${unit_pattern} ]]; then
            echo "invalid observer scope marker/unit" >&2
            return 1
        fi
        if [[ -n "${OBSERVER_SCOPE_PARENT:-}" ]]; then
            echo "nested observer scope is not permitted" >&2
            return 1
        fi
        return 0
    fi
    if [[ -n "${marker}" || -n "${declared}" ]]; then
        echo "incomplete observer scope marker" >&2
        return 1
    fi
    if ! command -v systemd-run >/dev/null 2>&1 ||
        ! command -v systemctl >/dev/null 2>&1 ||
        ! command -v python3 >/dev/null 2>&1; then
        echo "user systemd scope support is unavailable" >&2
        return 1
    fi
    if ! systemctl --user show-environment >/dev/null 2>&1; then
        echo "user systemd manager is unavailable" >&2
        return 1
    fi
    local unit timestamp nonce
    timestamp="$(date -u +%Y%m%dT%H%M%SZ)"
    nonce="${BASHPID}-${RANDOM}"
    unit="ogc-large-ref-merge-${timestamp}-${nonce}.service"
    if [[ ! "${unit}" =~ ${unit_pattern} ]]; then
        echo "generated observer unit is not allowlisted" >&2
        return 1
    fi
    local caller_uid caller_user caller_home runtime_dir runtime_uid runtime_mode bus_path bus_uid
    local parent_prefix parent_device parent_inode parent_uid parent_mode
    caller_uid="$(/usr/bin/id -u)"
    caller_user="$(/usr/bin/id -un)"
    caller_home="$(/usr/bin/getent passwd "${caller_uid}" | /usr/bin/awk -F: 'NR == 1 { print $6; exit }')"
    caller_home="$(realpath -e -- "${caller_home}" 2>/dev/null || true)"
    runtime_dir="/run/user/${caller_uid}"
    runtime_uid="$(stat -Lc '%u' "${runtime_dir}" 2>/dev/null || true)"
    runtime_mode="$(stat -Lc '%a' "${runtime_dir}" 2>/dev/null || true)"
    bus_path="${runtime_dir}/bus"
    bus_uid="$(stat -Lc '%u' "${bus_path}" 2>/dev/null || true)"
    if [[ ! "${caller_uid}" =~ ^[0-9]+$ || -z "${caller_user}" ||
        ! "${caller_user}" =~ ^[A-Za-z0-9._-]+$ || "${caller_home}" != /* ||
        "$(realpath -e -- "${caller_home}" 2>/dev/null || true)" != "${caller_home}" ||
        ! -d "${caller_home}" || -L "${caller_home}" ||
        "$(stat -Lc '%u' "${caller_home}" 2>/dev/null || true)" != "${caller_uid}" ||
        $((8#$(stat -Lc '%a' "${caller_home}" 2>/dev/null || echo 777) & 18)) != 0 ||
        "$(realpath -e -- "${runtime_dir}" 2>/dev/null || true)" != "${runtime_dir}" ||
        ! -d "${runtime_dir}" || -L "${runtime_dir}" || "${runtime_uid}" != "${caller_uid}" ||
        ! "${runtime_mode}" =~ ^[0-7]+$ || $((8#${runtime_mode} & 18)) != 0 ||
        ! -S "${bus_path}" || -L "${bus_path}" ||
        "$(realpath -e -- "${bus_path}" 2>/dev/null || true)" != "${bus_path}" ||
        "${bus_uid}" != "${caller_uid}" ]]; then
        echo "bounded user runtime/DBus environment is unavailable" >&2
        return 1
    fi
    local -a scope_environment=(
        "OBSERVER_SCOPE_INNER=1"
        "OBSERVER_SCOPE_UNIT=${unit}"
        "HOME=${caller_home}"
        "USER=${caller_user}"
        "LOGNAME=${caller_user}"
        "PATH=/usr/bin:/bin"
        "LC_ALL=C"
        "LANG=C"
        "TERM=dumb"
        "SHELL=/bin/bash"
        "XDG_RUNTIME_DIR=${runtime_dir}"
        "DBUS_SESSION_BUS_ADDRESS=unix:path=${bus_path}"
    )
    # Descriptor parents cannot cross the user-manager boundary as live FDs;
    # carry only their pre-bound scalar identities. The inner owner reopens
    # each canonical parent with O_NOFOLLOW and rejects any replacement.
    for parent_prefix in RUNTIME CAPTURE; do
        parent_device="F284B_${parent_prefix}_PARENT_DEVICE"
        parent_inode="F284B_${parent_prefix}_PARENT_INODE"
        parent_uid="F284B_${parent_prefix}_PARENT_UID"
        parent_mode="F284B_${parent_prefix}_PARENT_MODE"
        if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]]; then
            # `${!name:-}` avoids set -u aborts on partial attacker input;
            # the tuple is then rejected as one bounded failure.
            [[ "${!parent_device:-}" =~ ^[0-9]+$ && "${!parent_inode:-}" =~ ^[1-9][0-9]*$ &&
                "${!parent_uid:-}" == "${caller_uid}" && "${!parent_mode:-}" == 700 ]] || return 1
            scope_environment+=("${parent_device}=${!parent_device}")
            scope_environment+=("${parent_inode}=${!parent_inode}")
            scope_environment+=("${parent_uid}=${!parent_uid}")
            scope_environment+=("${parent_mode}=${!parent_mode}")
        elif [[ "${!parent_device+x}" == x || "${!parent_inode+x}" == x ||
            "${!parent_uid+x}" == x || "${!parent_mode+x}" == x ]]; then
            return 1
        fi
    done
    # The authenticated plugin choice is made before entering this transient
    # service.  Forward only the two exact caller inputs needed to repeat that
    # gate inside the service; arbitrary environment is intentionally not
    # copied into the private experiment.
    if [[ "${GRASS_ORACLE_PLUGIN_SOURCE+x}" == x ]]; then
        scope_environment+=("GRASS_ORACLE_PLUGIN_SOURCE=${GRASS_ORACLE_PLUGIN_SOURCE}")
    fi
    if [[ "${GRASS_ORACLE_PLUGIN_SHA256+x}" == x ]]; then
        scope_environment+=("GRASS_ORACLE_PLUGIN_SHA256=${GRASS_ORACLE_PLUGIN_SHA256}")
    fi
    if [[ "${OBSERVER_AUTHENTICATED_SCRIPT_SHA256+x}" == x ||
        "${OBSERVER_AUTHENTICATED_SCRIPT_SIZE+x}" == x ]]; then
        [[ "${OBSERVER_AUTHENTICATED_SCRIPT_SHA256:-}" =~ ^[0-9a-f]{64}$ &&
            "${OBSERVER_AUTHENTICATED_SCRIPT_SIZE:-}" =~ ^[1-9][0-9]{0,7}$ ]] || {
            echo "authenticated observer script contract is incomplete" >&2
            return 1
        }
        scope_environment+=(
            "OBSERVER_AUTHENTICATED_SCRIPT_SHA256=${OBSERVER_AUTHENTICATED_SCRIPT_SHA256}"
            "OBSERVER_AUTHENTICATED_SCRIPT_SIZE=${OBSERVER_AUTHENTICATED_SCRIPT_SIZE}"
        )
    fi
    # --scope --wait is not accepted by the pinned systemd.  This transient
    # exec service is the tested equivalent and is collected before returning.
    local -a scoped_command=(/usr/bin/bash "${script_path}" "$@")
    if [[ -n "${OBSERVER_AUTHENTICATED_SCRIPT_SHA256:-}" ]]; then
        # Authenticate and hold the runner script in the service process
        # before Bash reads it.  The held descriptor is the execution source,
        # so a path replacement between hashing and interpretation cannot
        # redirect the service to a second script.
        scoped_command=(/usr/bin/python3 -I -c '
import hashlib, os, stat, sys
path, expected_hash, expected_size = sys.argv[1:4]
if (not path.startswith("/") or "\x00" in path or os.path.realpath(path) != path or
    os.path.islink(path)):
    raise SystemExit(125)
info = os.lstat(path)
if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
    stat.S_IMODE(info.st_mode) != 0o755 or info.st_size != int(expected_size)):
    raise SystemExit(125)
fd = os.open(path, os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0))
try:
    held = os.fstat(fd)
    digest = hashlib.sha256()
    total = 0
    while True:
        chunk = os.read(fd, 65536)
        if not chunk:
            break
        total += len(chunk)
        if total > 128 * 1024 * 1024:
            raise SystemExit(125)
        digest.update(chunk)
    if (total != int(expected_size) or digest.hexdigest() != expected_hash or
        held.st_dev != info.st_dev or held.st_ino != info.st_ino):
        raise SystemExit(125)
    os.set_inheritable(fd, True)
    script = "/proc/self/fd/" + str(fd)
    os.execv("/usr/bin/bash", ["/usr/bin/bash", script, *sys.argv[4:]])
finally:
    os.close(fd)
' -- "${script_path}" "${OBSERVER_AUTHENTICATED_SCRIPT_SHA256}" \
            "${OBSERVER_AUTHENTICATED_SCRIPT_SIZE}" "$@")
    fi
    exec systemd-run --user --unit="${unit}" --service-type=exec \
        --collect --wait --quiet --same-dir \
        --property=KillMode=control-group --property=TimeoutStopSec=30s \
        /usr/bin/env -i "${scope_environment[@]}" \
        "${scoped_command[@]}"
}

observer_scope_validate_and_hold()
{
    local unit="${OBSERVER_SCOPE_UNIT:-}"
    local unit_pattern='^ogc-large-ref-merge-[0-9]{8}T[0-9]{6}Z-[0-9]+-[0-9]+\.service$'
    local helper_directory helper output relative device inode
    if [[ ! "${unit}" =~ ${unit_pattern} ]]; then
        echo "observer scope unit is absent or malformed" >&2
        return 1
    fi
    helper_directory="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
    helper="${OBSERVER_CGROUP_SCOPE_PY:-${helper_directory}/observer-cgroup-scope.py}"
    observer_f284b_admit_cgroup_helper "${helper}" || {
        echo "observer cgroup validator identity is not authenticated" >&2
        return 1
    }
    output="$(python3 "${helper}" "${unit}")" || {
        echo "observer scope/cgroup validation failed" >&2
        return 1
    }
    read -r relative device inode <<<"${output}"
    if [[ -z "${relative}" || ! "${device}" =~ ^[0-9]+$ ||
        ! "${inode}" =~ ^[0-9]+$ || "${relative}" != /* ||
        "${relative}" == *..* ]]; then
        echo "observer scope validator emitted malformed identity" >&2
        return 1
    fi
    local cgroup_path="/sys/fs/cgroup${relative}"
    if [[ ! -d "${cgroup_path}" || -L "${cgroup_path}" ||
        ! -f "${cgroup_path}/cgroup.procs" || -L "${cgroup_path}/cgroup.procs" ]]; then
        echo "observer cgroup directory is not a safe held directory" >&2
        return 1
    fi
    exec {OBSERVER_CGROUP_DIR_FD}<"${cgroup_path}"
    OBSERVER_CGROUP_DEVICE="$(stat -Lc '%d' "/proc/self/fd/${OBSERVER_CGROUP_DIR_FD}" 2>/dev/null || true)"
    OBSERVER_CGROUP_INODE="$(stat -Lc '%i' "/proc/self/fd/${OBSERVER_CGROUP_DIR_FD}" 2>/dev/null || true)"
    if [[ "${OBSERVER_CGROUP_DEVICE}" != "${device}" ||
        "${OBSERVER_CGROUP_INODE}" != "${inode}" ]]; then
        echo "observer cgroup identity changed while opening" >&2
        return 1
    fi
    export OBSERVER_CGROUP_DIR_FD OBSERVER_CGROUP_DEVICE OBSERVER_CGROUP_INODE
    export OBSERVER_CGROUP_PATH="${relative}" OBSERVER_CGROUP_SCOPE_UNIT="${unit}"
    return 0
}
