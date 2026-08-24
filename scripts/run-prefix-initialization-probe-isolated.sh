#!/usr/bin/env bash
set -euo pipefail
umask 077

# Developer-only harmless Proton-prefix probe.  It deliberately runs no game,
# launcher, Gamescope, SKSE, or modlist path.  The outer invocation enters the
# same authenticated transient service/cgroup boundary as the large-reference
# runner; the inner invocation performs only `proton run cmd.exe /c exit`.
project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
script_path="$(realpath -e -- "${BASH_SOURCE[0]}" 2>/dev/null || true)"
source "${project_root}/scripts/observer-cgroup-scope.sh"
if [[ -z "${script_path}" || ! -f "${script_path}" || -L "${script_path}" ]]; then
    echo "prefix probe script identity could not be held" >&2
    exit 1
fi
observer_scope_bootstrap "${script_path}"
observer_scope_validate_and_hold || exit 1
source "${project_root}/scripts/observer-process-lifecycle.sh"
observer_enable_cgroup_scope || {
    echo "authenticated prefix-probe cgroup boundary could not be enabled" >&2
    exit 1
}
observer_register_sensitive_fd "${OBSERVER_CGROUP_DIR_FD}" || exit 1

runtime_private="$(realpath -e -- "${project_root}/runtime/private" 2>/dev/null || true)"
captures_root="$(realpath -e -- "${project_root}/captures/private" 2>/dev/null || true)"
proton_root="${PROTON_ROOT:-/var/home/luke/.local/share/Steam/steamapps/common/Proton 10.0}"
steam_client="${STEAM_CLIENT_ROOT:-/var/home/luke/.local/share/Steam}"
if [[ -z "${runtime_private}" || ! -d "${runtime_private}" || -L "${runtime_private}" ||
    -z "${captures_root}" || ! -d "${captures_root}" || -L "${captures_root}" ]]; then
    echo "private runtime/capture roots are not real directories" >&2
    exit 1
fi
if [[ -z "${proton_root}" || "${proton_root}" != /* || ! -d "${proton_root}" || -L "${proton_root}" ]]; then
    echo "selected Proton root is not a real absolute directory" >&2
    exit 1
fi
proton_root="$(realpath -e -- "${proton_root}" 2>/dev/null || true)"
proton_bin="${proton_root}/proton"
wineserver_bin="${proton_root}/files/bin/wineserver"
if [[ ! -f "${proton_bin}" || -L "${proton_bin}" || ! -f "${wineserver_bin}" || -L "${wineserver_bin}" ]]; then
    echo "selected Proton binaries are missing or symlinked" >&2
    exit 1
fi
if [[ -z "${steam_client}" || "${steam_client}" != /* || ! -d "${steam_client}" || -L "${steam_client}" ]]; then
    echo "Steam client root is not a real absolute directory" >&2
    exit 1
fi
steam_client="$(realpath -e -- "${steam_client}" 2>/dev/null || true)"
steamapps_root="${steam_client}/steamapps"
if [[ ! -d "${steamapps_root}" || -L "${steamapps_root}" ]]; then
    echo "Steam client has no safe steamapps directory" >&2
    exit 1
fi

probe_stamp="$(date -u +%Y%m%dT%H%M%SZ)"
capture_candidate="${captures_root}/prefix-initialization-probe-${probe_stamp}-$$"
runtime_root="${runtime_private}/prefix-initialization-probe-${probe_stamp}-$$"
prefix_root="${runtime_root}/compatdata"
prefix_pfx="${prefix_root}/pfx"
if [[ -e "${capture_candidate}" || -L "${capture_candidate}" ||
    -e "${runtime_root}" || -L "${runtime_root}" ]]; then
    echo "fresh prefix-probe paths already exist" >&2
    exit 1
fi
mkdir -m 700 -- "${capture_candidate}" "${runtime_root}" "${prefix_root}"
capture_directory="$(realpath -e -- "${capture_candidate}")"
exec {capture_directory_fd}<"${capture_directory}"
observer_register_sensitive_fd "${capture_directory_fd}" || exit 1
capture_directory_device="$(stat -Lc '%d' "/proc/self/fd/${capture_directory_fd}")"
capture_directory_inode="$(stat -Lc '%i' "/proc/self/fd/${capture_directory_fd}")"
mkdir -m 700 -- "${capture_directory}/proton-logs"
exec {runtime_directory_fd}<"${runtime_root}"
observer_register_sensitive_fd "${runtime_directory_fd}" || exit 1
runtime_directory_device="$(stat -Lc '%d' "/proc/self/fd/${runtime_directory_fd}")"
runtime_directory_inode="$(stat -Lc '%i' "/proc/self/fd/${runtime_directory_fd}")"
OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD="${runtime_directory_fd}"
OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE="${runtime_directory_device}"
OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE="${runtime_directory_inode}"
export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE
if ! observer_prefix_scope_is_safe "${runtime_root}" "${prefix_root}" "${prefix_pfx}"; then
    echo "prefix-probe containment could not be established" >&2
    exit 1
fi

OBSERVER_PREFIX_INITIALIZED=0
OBSERVER_RUNNER_CLEANUP_DONE=0
OBSERVER_RUNNER_CLEANUP_STATUS=1
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_FD="${runtime_directory_fd}"
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_DEVICE="${runtime_directory_device}"
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_INODE="${runtime_directory_inode}"
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_FD="${capture_directory_fd}"
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_DEVICE="${capture_directory_device}"
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_INODE="${capture_directory_inode}"
OBSERVER_TAGGED_HELPER_DIAGNOSTIC_WRITER="${project_root}/tools/write_large_ref_prefix_initialization.py"
runner_final_success=0
cleanup()
{
    local original_status="$?" cleanup_status=1
    set +e
    observer_runner_cleanup 1
    cleanup_status=$?
    if [[ "${OBSERVER_TAGGED_HELPER_DIAGNOSTIC_PENDING:-0}" == 1 ]]; then
        observer_finalize_tagged_helper_diagnostic || cleanup_status=1
    fi
    if [[ "${original_status}" == 0 && "${cleanup_status}" == 0 ]]; then
        observer_finalize_runtime_root_retained || cleanup_status=1
    fi
    trap - EXIT
    echo "prefix-initialization-probe status=${original_status} cleanup=${cleanup_status} capture=${capture_directory} runtime=${runtime_root}" >&2
    exit $(( original_status != 0 || cleanup_status != 0 ))
}
trap cleanup EXIT
trap 'exit 143' INT TERM

helper_status=0
export STEAM_COMPAT_DATA_PATH="${prefix_root}" WINEPREFIX="${prefix_pfx}"
export STEAM_COMPAT_CLIENT_INSTALL_PATH="${steam_client}" STEAM_COMPAT_APP_ID=489830
export SteamAppId=489830 SteamGameId=489830
observer_run_tagged_helper prefix-initialization \
    "${proton_bin}" run cmd.exe /c exit ||
    helper_status=$?
if [[ "${OBSERVER_TAGGED_HELPER_TIMED_OUT:-0}" != 1 ]]; then
    observer_finalize_tagged_helper_diagnostic || {
        echo "prefix-initialization-probe diagnostic preservation failed" >&2
        exit 1
    }
fi
if [[ "${helper_status}" != 0 ||
    "${OBSERVER_TAGGED_HELPER_IDENTITY_ERROR:-0}" == 1 ]]; then
    echo "prefix-initialization-probe refused: helper_status=${OBSERVER_TAGGED_HELPER_EXIT_STATUS:-null} timed_out=${OBSERVER_TAGGED_HELPER_TIMED_OUT:-0} identity=${OBSERVER_TAGGED_HELPER_IDENTITY_STATUS:-not-observed} diagnostic=${capture_directory}/PrefixInitialization.json" >&2
    exit 1
fi
if [[ ! -d "${prefix_pfx}" || -L "${prefix_pfx}" ]]; then
    echo "prefix-initialization-probe did not create a dedicated prefix" >&2
    exit 1
fi
OBSERVER_PREFIX_INITIALIZED=1
runner_final_success=1
exit 0
