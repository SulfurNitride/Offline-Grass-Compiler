#!/usr/bin/env bash

# The isolated large-reference runner enters this helper before it creates a
# capture/runtime directory or invokes Proton.  A transient service is used as
# the host's proven equivalent to a scope: systemd 259 rejects --scope and
# --wait together, while --service-type=exec --wait --collect gives the same
# bounded foreground lifetime and KillMode=control-group containment.

observer_scope_bootstrap()
{
    local script_path="$1"
    shift
    local marker="${OBSERVER_SCOPE_INNER:-}"
    local declared="${OBSERVER_SCOPE_UNIT:-}"
    local helper="$(dirname -- "${BASH_SOURCE[0]}")/observer-cgroup-scope.py"
    local unit_pattern='^ogc-large-ref-merge-[0-9]{8}T[0-9]{6}Z-[0-9]+-[0-9]+\.service$'
    if [[ ! -f "${helper}" || -L "${helper}" ]]; then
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
    local -a scope_environment=(
        "OBSERVER_SCOPE_INNER=1"
        "OBSERVER_SCOPE_UNIT=${unit}"
    )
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
    # --scope --wait is not accepted by the pinned systemd.  This transient
    # exec service is the tested equivalent and is collected before returning.
    exec systemd-run --user --unit="${unit}" --service-type=exec \
        --collect --wait --quiet --same-dir \
        --property=KillMode=control-group --property=TimeoutStopSec=30s \
        env "${scope_environment[@]}" \
        bash "${script_path}" "$@"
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
    helper="${helper_directory}/observer-cgroup-scope.py"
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
