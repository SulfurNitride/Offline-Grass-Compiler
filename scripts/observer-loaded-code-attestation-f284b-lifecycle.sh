#!/usr/bin/env bash

# F-284B's future schema-8 owner boundary.  This file is source-only: the
# public runner includes it, but its real entry point is behind the runner's
# compile-time launch gate. Keeping the orchestration in one shell boundary
# prevents the Python fake/process-group harness becoming a Proton path.

f284b_validate_held_source_path()
{
    local path="${1:-}" fd="${2:-}" identity="${3:-}" expected_size="${4:-}"
    local expected_sha="${5:-}" token token_fd token_identity token_size token_sha
    local actual_size actual_sha found=0
    [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 &&
        "${fd}" =~ ^[0-9]+$ && "${fd}" -ge 3 && "${fd}" -le 1048575 &&
        "${path}" == "/proc/self/fd/${fd}" &&
        "${identity}" =~ ^[0-9]+:[0-9]+:[0-9]+:[0-9]+$ ]] || return 1
    for token in ${F284B_HELD_FDS:-}; do
        [[ "${token}" == "${fd}" ]] && found=1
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

f284b_validate_project_helper_use()
{
    # Point-of-use authentication for every project-owned executable/source.
    # The held registry is the authority; callers cannot provide an expected
    # identity or substitute a public pathname in descriptor mode.
    local label="${1:-}" path="${2:-}" fd identity expected_size expected_sha
    case "${label}" in
        PACKET|MANIFEST_PACKET) fd="${F284B_MANIFEST_PACKET_FD:-}"; identity="${F284B_MANIFEST_PACKET_IDENTITY:-}"; expected_size="${F284B_MANIFEST_PACKET_SIZE:-}"; expected_sha="${F284B_MANIFEST_PACKET_SHA256:-}" ;;
        MANIFEST) fd="${F284B_MANIFEST_FD:-}"; identity="${F284B_MANIFEST_IDENTITY:-}"; expected_size="${F284B_MANIFEST_SIZE:-}"; expected_sha="${F284B_MANIFEST_SHA256:-}" ;;
        ROOT_HELPER) fd="${F284B_ROOT_HELPER_FD:-}"; identity="${F284B_ROOT_HELPER_IDENTITY:-}"; expected_size="${F284B_ROOT_HELPER_SIZE:-}"; expected_sha="${F284B_ROOT_HELPER_SHA256:-}" ;;
        OUTCOME_WRITER) fd="${F284B_OUTCOME_WRITER_FD:-}"; identity="${F284B_OUTCOME_WRITER_IDENTITY:-}"; expected_size="${F284B_OUTCOME_WRITER_SIZE:-}"; expected_sha="${F284B_OUTCOME_WRITER_SHA256:-}" ;;
        LIFECYCLE_WRITER) fd="${F284B_LIFECYCLE_WRITER_FD:-}"; identity="${F284B_LIFECYCLE_WRITER_IDENTITY:-}"; expected_size="${F284B_LIFECYCLE_WRITER_SIZE:-}"; expected_sha="${F284B_LIFECYCLE_WRITER_SHA256:-}" ;;
        NORMALIZER) fd="${F284B_NORMALIZER_FD:-}"; identity="${F284B_NORMALIZER_IDENTITY:-}"; expected_size="${F284B_NORMALIZER_SIZE:-}"; expected_sha="${F284B_NORMALIZER_SHA256:-}" ;;
        LAND_PRIVATE_ROOT) fd="${F284B_LAND_PRIVATE_ROOT_FD:-}"; identity="${F284B_LAND_PRIVATE_ROOT_IDENTITY:-}"; expected_size="${F284B_LAND_PRIVATE_ROOT_SIZE:-}"; expected_sha="${F284B_LAND_PRIVATE_ROOT_SHA256:-}" ;;
        DESCRIPTOR_IO) fd="${F284B_DESCRIPTOR_IO_FD:-}"; identity="${F284B_DESCRIPTOR_IO_IDENTITY:-}"; expected_size="${F284B_DESCRIPTOR_IO_SIZE:-}"; expected_sha="${F284B_DESCRIPTOR_IO_SHA256:-}" ;;
        SHELL_RUNNER) fd="${F284B_SHELL_RUNNER_FD:-}"; identity="${F284B_SHELL_RUNNER_IDENTITY:-}"; expected_size="${F284B_RUNNER_SIZE:-}"; expected_sha="${F284B_RUNNER_SHA256:-}" ;;
        PYTHON_RUNNER) fd="${F284B_PYTHON_RUNNER_FD:-}"; identity="${F284B_PYTHON_RUNNER_IDENTITY:-}"; expected_size="${F284B_PYTHON_RUNNER_SIZE:-}"; expected_sha="${F284B_PYTHON_RUNNER_SHA256:-}" ;;
        CGROUP_SCOPE) fd="${F284B_CGROUP_SCOPE_FD:-}"; identity="${F284B_CGROUP_SCOPE_IDENTITY:-}"; expected_size="${F284B_CGROUP_SCOPE_SIZE:-}"; expected_sha="${F284B_CGROUP_SCOPE_SHA256:-}" ;;
        CGROUP_SCOPE_PY) fd="${F284B_CGROUP_SCOPE_PY_FD:-}"; identity="${F284B_CGROUP_SCOPE_PY_IDENTITY:-}"; expected_size="${F284B_CGROUP_SCOPE_PY_SIZE:-}"; expected_sha="${F284B_CGROUP_SCOPE_PY_SHA256:-}" ;;
        OBSERVER_LIFECYCLE) fd="${F284B_OBSERVER_LIFECYCLE_FD:-}"; identity="${F284B_OBSERVER_LIFECYCLE_IDENTITY:-}"; expected_size="${F284B_OBSERVER_LIFECYCLE_SIZE:-}"; expected_sha="${F284B_OBSERVER_LIFECYCLE_SHA256:-}" ;;
        PREFIX_SCANNER) fd="${F284B_PREFIX_SCANNER_FD:-}"; identity="${F284B_PREFIX_SCANNER_IDENTITY:-}"; expected_size="${F284B_PREFIX_SCANNER_SIZE:-}"; expected_sha="${F284B_PREFIX_SCANNER_SHA256:-}" ;;
        PREFIX_SCAN_CAPTURE) fd="${F284B_PREFIX_SCAN_CAPTURE_FD:-}"; identity="${F284B_PREFIX_SCAN_CAPTURE_IDENTITY:-}"; expected_size="${F284B_PREFIX_SCAN_CAPTURE_SIZE:-}"; expected_sha="${F284B_PREFIX_SCAN_CAPTURE_SHA256:-}" ;;
        PROTON) fd="${F284B_PROTON_FD:-}"; identity="${F284B_PROTON_IDENTITY:-}"; expected_size="${F284B_PROTON_SIZE:-}"; expected_sha="${F284B_PROTON_SHA256:-}" ;;
        GAMESCOPE) fd="${F284B_GAMESCOPE_FD:-}"; identity="${F284B_GAMESCOPE_IDENTITY:-}"; expected_size="${F284B_GAMESCOPE_SIZE:-}"; expected_sha="${F284B_GAMESCOPE_SHA256:-}" ;;
        *) return 1 ;;
    esac
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]]; then
        f284b_validate_held_source_path "${path}" "${fd}" "${identity}" "${expected_size}" "${expected_sha}"
    else
        [[ "${path}" == /* && -f "${path}" && ! -L "${path}" &&
            "$(realpath -e -- "${path}" 2>/dev/null || true)" == "${path}" ]]
    fi
}

f284b_project_helper_path()
{
    # Return the descriptor-rooted path for one already authenticated helper.
    # This is intentionally a closed label map.  Callers cannot supply a
    # pathname (or a replacement executable) at the point of use.
    local label="${1:-}" fd
    case "${label}" in
        PACKET|MANIFEST_PACKET) fd="${F284B_MANIFEST_PACKET_FD:-}" ;;
        MANIFEST) fd="${F284B_MANIFEST_FD:-}" ;;
        ROOT_HELPER) fd="${F284B_ROOT_HELPER_FD:-}" ;;
        OUTCOME_WRITER) fd="${F284B_OUTCOME_WRITER_FD:-}" ;;
        LIFECYCLE_WRITER) fd="${F284B_LIFECYCLE_WRITER_FD:-}" ;;
        NORMALIZER) fd="${F284B_NORMALIZER_FD:-}" ;;
        LAND_PRIVATE_ROOT) fd="${F284B_LAND_PRIVATE_ROOT_FD:-}" ;;
        DESCRIPTOR_IO) fd="${F284B_DESCRIPTOR_IO_FD:-}" ;;
        SHELL_RUNNER) fd="${F284B_SHELL_RUNNER_FD:-}" ;;
        PYTHON_RUNNER) fd="${F284B_PYTHON_RUNNER_FD:-}" ;;
        CGROUP_SCOPE) fd="${F284B_CGROUP_SCOPE_FD:-}" ;;
        CGROUP_SCOPE_PY) fd="${F284B_CGROUP_SCOPE_PY_FD:-}" ;;
        OBSERVER_LIFECYCLE) fd="${F284B_OBSERVER_LIFECYCLE_FD:-}" ;;
        PREFIX_SCANNER) fd="${F284B_PREFIX_SCANNER_FD:-}" ;;
        PREFIX_SCAN_CAPTURE) fd="${F284B_PREFIX_SCAN_CAPTURE_FD:-}" ;;
        PROTON) fd="${F284B_PROTON_FD:-}" ;;
        GAMESCOPE) fd="${F284B_GAMESCOPE_FD:-}" ;;
        *) return 1 ;;
    esac
    [[ "${fd}" =~ ^[0-9]+$ && "${fd}" -ge 3 && "${fd}" -le 1048575 ]] || return 1
    printf '/proc/self/fd/%s\n' "${fd}"
}

f284b_run_python_helper()
{
    # Every project-owned Python invocation goes through this point-of-use
    # check.  In descriptor mode the executable is selected solely from the
    # retained registry and is invoked through its held FD.  There is no
    # pathname fallback in the future owner boundary.
    local label="${1:-}" path requested=""
    shift || return 1
    if [[ "${1:-}" == --path ]]; then
        [[ -n "${2:-}" ]] || return 1
        requested="${2}"
        shift 2
    fi
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]]; then
        path="$(f284b_project_helper_path "${label}")" || return 1
        [[ -z "${requested}" || "${requested}" == "${path}" ]] || return 1
        f284b_validate_project_helper_use "${label}" "${path}" || return 1
    else
        path="$(realpath -e -- "${requested}" 2>/dev/null || true)"
        [[ "${path}" == /* && -f "${path}" && ! -L "${path}" &&
            "$(realpath -e -- "${path}" 2>/dev/null || true)" == "${path}" ]] || return 1
    fi
    /usr/bin/python3 -I "${path}" "$@"
}

f284b_register_held_source_as()
{
    # Register a directly executed host/runtime binary in the same closed
    # descriptor registry as project helpers. Point-of-use checks then bind
    # its size and digest as well as its dev/inode/uid/mode identity.
    local label="${1:-}" fd="${2:-}" expected_size="${3:-}" expected_sha="${4:-}"
    local owner_class="${5:-user}" expected_uid identity existing existing_fd
    case "${owner_class}" in
        user) expected_uid="$(id -u)" ;;
        root) expected_uid=0 ;;
        *) return 1 ;;
    esac
    f284b_fd_is_valid "${fd}" || return 1
    [[ "${expected_size}" =~ ^[1-9][0-9]*$ &&
        "${expected_sha}" =~ ^[0-9a-f]{64}$ ]] || return 1
    identity="$(stat -Lc '%d:%i:%u:%a' -- "/proc/self/fd/${fd}" 2>/dev/null || true)"
    [[ "${identity}" =~ ^[0-9]+:[0-9]+:${expected_uid}:([0-7]+)$ ]] || return 1
    [[ "$(stat -Lc '%s' -- "/proc/self/fd/${fd}" 2>/dev/null || true)" == "${expected_size}" &&
        "$(sha256sum -- "/proc/self/fd/${fd}" 2>/dev/null | awk '{print $1}')" == "${expected_sha}" ]] || return 1
    printf -v "F284B_${label}_FD" '%s' "${fd}"
    printf -v "F284B_${label}_IDENTITY" '%s' "${identity}"
    printf -v "F284B_${label}_SIZE" '%s' "${expected_size}"
    printf -v "F284B_${label}_SHA256" '%s' "${expected_sha}"
    export "F284B_${label}_FD" "F284B_${label}_IDENTITY" \
        "F284B_${label}_SIZE" "F284B_${label}_SHA256"
    existing=0
    for existing_fd in ${F284B_HELD_FDS:-}; do
        [[ "${existing_fd}" == "${fd}" ]] && existing=1
    done
    if [[ "${existing}" == 0 ]]; then
        F284B_HELD_FDS="${F284B_HELD_FDS:+${F284B_HELD_FDS} }${fd}"
        F284B_HELD_FD_META="${F284B_HELD_FD_META:+${F284B_HELD_FD_META} }${fd}|${identity}|${expected_size}|${expected_sha}"
        export F284B_HELD_FDS F284B_HELD_FD_META
    fi
}

f284b_hold_packet_tool()
{
    # The lifecycle's fixed packet identity is the root of trust for public
    # packet preflight/print. It is intentionally independent of packet
    # contents, manifest values, and user-supplied arguments.
    local root="${1:?project root required}"
    local packet="${root}/tools/loaded_code_attestation_launch_packet_f284b.py"
    local manifest="${root}/tools/loaded_code_attestation_launch_manifest_f284b.json"
    local fd manifest_fd identity manifest_identity
    f284b_hold_authenticated_source "${packet}" \
        bdc70035f37b4823258d26bdeff97e6f311a5d1b81c05a4b3ad3537d4dee2d13 644 22850 user || return 1
    fd="${F284B_HELD_SOURCE_FD}"
    identity="$(stat -Lc '%d:%i:%u:%a' -- "/proc/self/fd/${fd}" 2>/dev/null || true)"
    [[ "${identity}" =~ ^[0-9]+:[0-9]+:$(id -u):644$ ]] || {
        eval "exec {fd}<&-"
        return 1
    }
    f284b_hold_manifest_source "${manifest}" || {
        eval "exec {fd}<&-"
        return 1
    }
    manifest_fd="${F284B_HELD_SOURCE_FD}"
    manifest_identity="$(stat -Lc '%d:%i:%u:%a' -- "/proc/self/fd/${manifest_fd}" 2>/dev/null || true)"
    [[ "${manifest_identity}" =~ ^[0-9]+:[0-9]+:$(id -u):644$ ]] || {
        eval "exec {manifest_fd}<&-"
        eval "exec {fd}<&-"
        return 1
    }
    F284B_MANIFEST_PACKET_FD="${fd}"
    F284B_MANIFEST_PACKET_IDENTITY="${identity}"
    F284B_MANIFEST_PACKET_SIZE=22850
    F284B_MANIFEST_PACKET_SHA256=bdc70035f37b4823258d26bdeff97e6f311a5d1b81c05a4b3ad3537d4dee2d13
    F284B_MANIFEST_FD="${manifest_fd}"
    F284B_MANIFEST_IDENTITY="${manifest_identity}"
    F284B_MANIFEST_SIZE="${F284B_HELD_SOURCE_SIZE}"
    F284B_MANIFEST_SHA256="${F284B_HELD_SOURCE_SHA256}"
    F284B_HELD_FDS="${F284B_HELD_FDS:+${F284B_HELD_FDS} }${fd} ${manifest_fd}"
    F284B_HELD_FD_META="${F284B_HELD_FD_META:+${F284B_HELD_FD_META} }${fd}|${identity}|22850|bdc70035f37b4823258d26bdeff97e6f311a5d1b81c05a4b3ad3537d4dee2d13 ${manifest_fd}|${manifest_identity}|${F284B_MANIFEST_SIZE}|${F284B_MANIFEST_SHA256}"
    F284B_DESCRIPTOR_MODE=1
    F284B_MANIFEST_PATH="/proc/self/fd/${manifest_fd}"
    export F284B_MANIFEST_PACKET_FD F284B_MANIFEST_PACKET_IDENTITY F284B_MANIFEST_PACKET_SIZE F284B_MANIFEST_PACKET_SHA256 \
        F284B_MANIFEST_FD F284B_MANIFEST_IDENTITY F284B_MANIFEST_SIZE F284B_MANIFEST_SHA256 F284B_MANIFEST_PATH \
        F284B_HELD_FDS F284B_HELD_FD_META F284B_DESCRIPTOR_MODE
    F284B_PACKET_PATH="/proc/self/fd/${fd}"
    export F284B_PACKET_PATH
    f284b_validate_project_helper_use PACKET "${F284B_PACKET_PATH}"
}

f284b_run_packet_tool()
{
    local root="${1:?project root required}"
    shift
    f284b_hold_packet_tool "${root}" || return 1
    f284b_validate_project_helper_use PACKET "${F284B_PACKET_PATH}" || return 1
    local manifest_fd="${F284B_MANIFEST_FD:-}"
    [[ "${manifest_fd}" =~ ^[0-9]+$ ]] || return 1
    F284B_MANIFEST_PATH="/proc/self/fd/${manifest_fd}" \
        f284b_run_python_helper PACKET --path "${F284B_PACKET_PATH}" "$@"
    local status=$?
    local fd="${F284B_MANIFEST_PACKET_FD}" token remaining="" metadata remaining_metadata=""
    eval "exec {fd}<&-" || return 1
    for token in ${F284B_HELD_FDS:-}; do
        [[ "${token}" == "${fd}" ]] || remaining="${remaining:+${remaining} }${token}"
    done
    for metadata in ${F284B_HELD_FD_META:-}; do
        [[ "${metadata%%|*}" == "${fd}" ]] || remaining_metadata="${remaining_metadata:+${remaining_metadata} }${metadata}"
    done
    F284B_HELD_FDS="${remaining}"
    F284B_HELD_FD_META="${remaining_metadata}"
    eval "exec {manifest_fd}<&-" || return 1
    remaining=""
    remaining_metadata=""
    for token in ${F284B_HELD_FDS:-}; do
        [[ "${token}" == "${manifest_fd}" ]] || remaining="${remaining:+${remaining} }${token}"
    done
    for metadata in ${F284B_HELD_FD_META:-}; do
        [[ "${metadata%%|*}" == "${manifest_fd}" ]] || remaining_metadata="${remaining_metadata:+${remaining_metadata} }${metadata}"
    done
    F284B_HELD_FDS="${remaining}"
    F284B_HELD_FD_META="${remaining_metadata}"
    unset F284B_MANIFEST_FD F284B_MANIFEST_IDENTITY F284B_MANIFEST_SIZE F284B_MANIFEST_SHA256 F284B_MANIFEST_PATH
    export F284B_HELD_FDS F284B_HELD_FD_META
    return "${status}"
}

f284b_run_fake_runner()
{
    local root="${1:?project root required}"
    shift
    local runner="${root}/tools/run_loaded_code_attestation_v8.py"
    f284b_hold_authenticated_source "${runner}" \
        18e91dcbd29b2a751fa55684bd3c9c79c4e8d8bb325eb528c976932b7cabcfa4 755 26877 user || return 1
    local fd="${F284B_HELD_SOURCE_FD}" runner_path="/proc/self/fd/${F284B_HELD_SOURCE_FD}"
    f284b_register_held_source_as PYTHON_RUNNER "${fd}" 26877 \
        18e91dcbd29b2a751fa55684bd3c9c79c4e8d8bb325eb528c976932b7cabcfa4 user || return 1
    F284B_DESCRIPTOR_MODE=1
    export F284B_DESCRIPTOR_MODE
    f284b_validate_project_helper_use PYTHON_RUNNER "${runner_path}" || return 1
    OGC_V8_PROJECT_ROOT="${root}" f284b_run_python_helper PYTHON_RUNNER --path "${runner_path}" "$@"
    local status=$?
    eval "exec {fd}<&-" || return 1
    return "${status}"
}

f284b_close_continuation_source()
{
    # tools/f284b_descriptor_io.py hold-exec necessarily keeps the lifecycle
    # source descriptor open while Bash parses this continuation.  It is not
    # part of the owner or child descriptor contract.  Close it only after
    # the function definitions have been parsed and verify that the exact FD
    # really disappeared; never close an arbitrary inherited descriptor.
    local fd="${F284B_CONTINUATION_SOURCE_FD:-}"
    [[ -n "${fd}" ]] || return 0
    [[ "${fd}" =~ ^[0-9]+$ && "${fd}" -ge 3 && "${fd}" -le 1048575 ]] || return 1
    eval "exec ${fd}>&-" || return 1
    [[ ! -e "/proc/self/fd/${fd}" ]] || return 1
    unset F284B_CONTINUATION_SOURCE_FD
    export F284B_CONTINUATION_SOURCE_FD
}

f284b_source_reviewed_observers()
{
    local root="${1:?project root required}"
    # The observer shell files are executable source, not data.  A pathname
    # check followed by `source "$path"` would leave a replacement window
    # between authentication and interpretation.  The real owner must have
    # retained all three descriptors in f284b_hold_project_helpers; the
    # fixture also uses that same held-source path.  There is intentionally no
    # pathname fallback here.
    local cgroup="${F284B_CGROUP_SCOPE_FD:+/proc/self/fd/${F284B_CGROUP_SCOPE_FD}}"
    local lifecycle="${F284B_OBSERVER_LIFECYCLE_FD:+/proc/self/fd/${F284B_OBSERVER_LIFECYCLE_FD}}"
    local scanner="${F284B_PREFIX_SCANNER_FD:+/proc/self/fd/${F284B_PREFIX_SCANNER_FD}}"
    local capture="${F284B_PREFIX_SCAN_CAPTURE_FD:+/proc/self/fd/${F284B_PREFIX_SCAN_CAPTURE_FD}}"
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" != 1 ]]; then
        # Direct source-only unit callers from the pre-F-284B observer tests
        # retain the historical three-file contract. The real branch always
        # sets descriptor mode through f284b_hold_project_helpers and takes
        # the strict four-helper path below.
        [[ -n "${cgroup}" && -n "${lifecycle}" && -n "${scanner}" &&
            -f "${cgroup}" && -f "${lifecycle}" && -f "${scanner}" ]] || return 1
        source "${cgroup}"
        source "${lifecycle}"
        OBSERVER_PREFIX_SCAN_TOOL="${scanner}"
        export OBSERVER_PREFIX_SCAN_TOOL
        return 0
    fi
    [[ -n "${cgroup}" && -n "${lifecycle}" && -n "${scanner}" && -n "${capture}" &&
        -f "${cgroup}" && -f "${lifecycle}" && -f "${scanner}" && -f "${capture}" ]] || return 1
    f284b_validate_project_helper_use CGROUP_SCOPE "${cgroup}" || return 1
    if [[ -n "${F284B_CGROUP_SCOPE_PY_FD:-}" ]]; then
        f284b_validate_project_helper_use CGROUP_SCOPE_PY \
            "/proc/self/fd/${F284B_CGROUP_SCOPE_PY_FD}" || return 1
    fi
    f284b_validate_project_helper_use OBSERVER_LIFECYCLE "${lifecycle}" || return 1
    f284b_validate_project_helper_use PREFIX_SCANNER "${scanner}" || return 1
    f284b_validate_project_helper_use PREFIX_SCAN_CAPTURE "${capture}" || return 1
    # The cgroup helper is source-only and the scanner is a separately
    # authenticated Python executable. Never source the latter as shell.
    if [[ -n "${F284B_CGROUP_SCOPE_PY_FD:-}" ]]; then
        OBSERVER_CGROUP_SCOPE_PY="/proc/self/fd/${F284B_CGROUP_SCOPE_PY_FD}"
        export OBSERVER_CGROUP_SCOPE_PY
    fi
    source "${cgroup}"
    source "${lifecycle}"
    OBSERVER_PREFIX_SCAN_TOOL="${scanner}"
    OBSERVER_PREFIX_SCAN_CAPTURE_TOOL="${capture}"
    export OBSERVER_PREFIX_SCAN_TOOL OBSERVER_PREFIX_SCAN_CAPTURE_TOOL
}

f284b_close_registered_helper_fds()
{
    # Only the previously authenticated helper set is eligible for this
    # close. Parent, lock, cgroup, and runtime descriptors are owned by the
    # surrounding boundary and are deliberately not included here.
    local registered="${1:-${F284B_HELD_FDS:-}}" registered_fd
    for registered_fd in ${registered}; do
        [[ "${registered_fd}" =~ ^[0-9]+$ && "${registered_fd}" -ge 3 &&
            "${registered_fd}" -le 1048575 ]] || return 1
        eval "exec ${registered_fd}>&-" || return 1
        [[ ! -e "/proc/self/fd/${registered_fd}" ]] || return 1
    done
}

f284b_hold_project_helpers()
{
    # Packet validation authenticates these source identities; this second
    # pass keeps the exact bytes open for the future owner boundary.  Tools
    # are later invoked through /proc/self/fd/<held-fd>, never by reopening a
    # mutable project pathname.  The list is closed and intentionally does
    # not include private runtime inputs.
    local root="${1:?project root required}" fd label path mode size digest identity
    local previous_fds="${F284B_HELD_FDS:-}"
    # A service/lock re-exec may carry the first authenticated helper set.
    # Close that set before replacing it so stale descriptors cannot leak to
    # the child or be mistaken for the new authenticated bytes. Parent and
    # cgroup descriptors are intentionally outside this helper set.
    f284b_close_registered_helper_fds "${previous_fds}" || return 1
    F284B_DESCRIPTOR_MODE=1
    F284B_HELD_FDS=""
    F284B_HELD_FD_META=""
    export F284B_DESCRIPTOR_MODE F284B_HELD_FDS F284B_HELD_FD_META
    local -a specs=(
        "ROOT_HELPER|tools/hold_land_texture_root.py|755|3417|d388ad455f9d4cbcb482211d4696d005e0e616426b7a1f5b616d5662ae1bb53f"
        "OUTCOME_WRITER|tools/write_loaded_code_attestation_runner_outcome.py|755|3923|ddda09975eb43c23d34b8bddfbb4e220e3c6297c27bab39fb975f52daab9482a"
        "LIFECYCLE_WRITER|tools/write_loaded_code_attestation_lifecycle.py|755|3485|5aec4e05c259772e3ac276127e1e9f178a43a4f396cd686e5aabe0854221813e"
        "NORMALIZER|tools/normalize_loaded_code_attestation_v8.py|755|12222|75f46a66fff1a57d351a06673b5d1cbf41c554b32626ee41f99b052ab8222654"
        "CGROUP_SCOPE|scripts/observer-cgroup-scope.sh|644|12957|4527a18244803ec9d642b7cf0c49bdb0c043f77f545bf9bbee612a6331d4b75f"
        "CGROUP_SCOPE_PY|scripts/observer-cgroup-scope.py|644|6082|b8a1cf9bd2ddcc385ee554abac2944c4ff7a9f28451baf46f28379a39b723175"
        "OBSERVER_LIFECYCLE|scripts/observer-process-lifecycle.sh|644|71230|a9ece057055c470d4bcd9443442a7b36de30b2d3b57d1b0ec8b549aaba626fad"
        "PREFIX_SCANNER|scripts/observer-prefix-process-scan.py|644|38602|c12058f5b9c9ef145e36854d88188b8ee586dd8da3490b9bdc026ab65eaeb590"
        "PREFIX_SCAN_CAPTURE|tools/capture_observer_prefix_scan.py|644|20951|b4767e041566fbfbb1b4e3660747279def5520a32c92d24bb54183d8a4590409"
        "LAND_PRIVATE_ROOT|scripts/observer-land-private-root.sh|644|1407|596c1641729369c3ef85f69ee977e4a32c473661bc17ec18dd76b16db24b1e6f"
        "DESCRIPTOR_IO|tools/f284b_descriptor_io.py|644|27187|080a1978d189fa93461291609e5de007a388d356a14de617612fd7fd36fea401"
        "MANIFEST_PACKET|tools/loaded_code_attestation_launch_packet_f284b.py|644|22850|bdc70035f37b4823258d26bdeff97e6f311a5d1b81c05a4b3ad3537d4dee2d13"
        "PYTHON_RUNNER|tools/run_loaded_code_attestation_v8.py|755|26877|18e91dcbd29b2a751fa55684bd3c9c79c4e8d8bb325eb528c976932b7cabcfa4"
        "VALIDATOR|tools/validate_loaded_code_attestation_launch_manifest_v8.py|644|3016|3b2da472aacda2480654476316b299e72d6763c05ffec0ae7008687be914eefc"
    )
    for label in "${specs[@]}"; do
        IFS='|' read -r label path mode size digest <<<"${label}"
        f284b_hold_authenticated_source "${root}/${path}" "${digest}" "${mode}" "${size}" user || return 1
        fd="${F284B_HELD_SOURCE_FD}"
        printf -v "F284B_${label}_FD" '%s' "${fd}"
        identity="$(stat -Lc '%d:%i:%u:%a' -- "/proc/self/fd/${fd}" 2>/dev/null || true)"
        [[ "${identity}" =~ ^[0-9]+:[0-9]+:[0-9]+:[0-9]+$ ]] || return 1
        printf -v "F284B_${label}_IDENTITY" '%s' "${identity}"
        printf -v "F284B_${label}_SIZE" '%s' "${size}"
        printf -v "F284B_${label}_SHA256" '%s' "${digest}"
        export "F284B_${label}_FD" "F284B_${label}_IDENTITY" \
            "F284B_${label}_SIZE" "F284B_${label}_SHA256"
        F284B_HELD_FDS="${F284B_HELD_FDS:+${F284B_HELD_FDS} }${fd}"
        F284B_HELD_FD_META="${F284B_HELD_FD_META:+${F284B_HELD_FD_META} }${fd}|${identity}|${size}|${digest}"
        export F284B_HELD_FDS F284B_HELD_FD_META
    done
    # The packet is executed through its held descriptor and consumes the
    # manifest through a separately held descriptor.  The manifest digest is
    # captured from those bytes here (it cannot be a lifecycle literal
    # because the manifest records this lifecycle's non-recursive identity).
    local manifest_source="${root}/tools/loaded_code_attestation_launch_manifest_f284b.json"
    f284b_hold_manifest_source "${manifest_source}" || return 1
    fd="${F284B_HELD_SOURCE_FD}"
    identity="$(stat -Lc '%d:%i:%u:%a' -- "/proc/self/fd/${fd}" 2>/dev/null || true)"
    f284b_register_held_source_as MANIFEST "${fd}" 9976 \
        "${F284B_HELD_SOURCE_SHA256}" user || return 1
    F284B_MANIFEST_PATH="/proc/self/fd/${fd}"
    export F284B_MANIFEST_PATH
    # The public shell runner cannot embed its own digest (and the lifecycle
    # digest is embedded by that runner).  Its packet preflight is the
    # external identity authority.  Obtain the expected runner identity from
    # the already-held packet helper, then hold the runner itself.  A real
    # caller never derives authority from the runner pathname; only the
    # inert fixture may use that fallback for its local process-free trace.
    if [[ -n "${F284B_RUNNER_PATH:-}" ]]; then
        local runner_stat runner_size runner_digest runner_binding
        runner_size="${F284B_RUNNER_SIZE:-}"
        runner_digest="${F284B_RUNNER_SHA256:-}"
        if [[ -z "${runner_size}" && -z "${runner_digest}" &&
              "${F284B_FIXTURE_MODE:-0}" != 1 ]]; then
            f284b_validate_project_helper_use PACKET \
                "/proc/self/fd/${F284B_MANIFEST_PACKET_FD}" || return 1
            f284b_validate_project_helper_use MANIFEST \
                "${F284B_MANIFEST_PATH:-/proc/self/fd/${F284B_MANIFEST_FD:-}}" || return 1
            runner_binding="$(F284B_MANIFEST_PATH="${F284B_MANIFEST_PATH}" \
                f284b_run_python_helper PACKET --path "/proc/self/fd/${F284B_MANIFEST_PACKET_FD}" --preflight 2>/dev/null || true)"
            read -r runner_digest runner_size < <(
                python3 -I -c 'import json,sys; d=json.load(sys.stdin); print(d.get("runner_sha256", ""), d.get("runner_size", ""))' <<<"${runner_binding}"
            )
        fi
        if [[ "${F284B_FIXTURE_MODE:-0}" == 1 &&
              -z "${runner_size}" && -z "${runner_digest}" ]]; then
            runner_stat="$(stat -Lc '%s:%u:%a:%d:%i' -- "${F284B_RUNNER_PATH}" 2>/dev/null || true)"
            runner_size="${runner_stat%%:*}"
            runner_digest="$(sha256sum -- "${F284B_RUNNER_PATH}" 2>/dev/null | awk '{print $1}')"
        fi
        [[ "${runner_size}" =~ ^[1-9][0-9]{0,7}$ &&
            "${runner_digest}" =~ ^[0-9a-f]{64}$ ]] || return 1
        runner_stat="$(stat -Lc '%s:%u:%a:%d:%i' -- "${F284B_RUNNER_PATH}" 2>/dev/null || true)"
        [[ "${runner_stat}" == "${runner_size}:$(id -u):755:"* ]] || return 1
        local observed_runner_digest
        observed_runner_digest="$(sha256sum -- "${F284B_RUNNER_PATH}" 2>/dev/null | awk '{print $1}')"
        [[ "${observed_runner_digest}" == "${runner_digest}" ]] || return 1
        F284B_RUNNER_SIZE="${runner_size}"
        F284B_RUNNER_SHA256="${runner_digest}"
        export F284B_RUNNER_SIZE F284B_RUNNER_SHA256
        f284b_hold_authenticated_source "${F284B_RUNNER_PATH}" "${runner_digest}" 755 \
            "${runner_size}" user || return 1
        printf -v "F284B_SHELL_RUNNER_FD" '%s' "${F284B_HELD_SOURCE_FD}"
        fd="${F284B_SHELL_RUNNER_FD}"
        identity="$(stat -Lc '%d:%i:%u:%a' -- "/proc/self/fd/${fd}" 2>/dev/null || true)"
        [[ "${identity}" =~ ^[0-9]+:[0-9]+:[0-9]+:755$ ]] || return 1
        printf -v "F284B_SHELL_RUNNER_IDENTITY" '%s' "${identity}"
        export F284B_SHELL_RUNNER_FD F284B_SHELL_RUNNER_IDENTITY
        F284B_HELD_FDS="${F284B_HELD_FDS:+${F284B_HELD_FDS} }${fd}"
        F284B_HELD_FD_META="${F284B_HELD_FD_META:+${F284B_HELD_FD_META} }${fd}|${identity}|${runner_size}|${runner_digest}"
        export F284B_HELD_FDS F284B_HELD_FD_META
    fi
    F284B_DESCRIPTOR_IO_PATH="/proc/self/fd/${F284B_DESCRIPTOR_IO_FD}"
    export F284B_DESCRIPTOR_IO_PATH
}

f284b_fd_is_valid()
{
    local fd="${1:-}"
    [[ "${fd}" =~ ^[0-9]+$ && "${fd}" -ge 3 ]]
}

f284b_descriptor_identity()
{
    local fd="${1:-}" expected="${2:-}" actual
    f284b_fd_is_valid "${fd}" || return 1
    [[ "${expected}" =~ ^[0-9]+:[0-9]+:[0-9]+:700$ ]] || return 1
    actual="$(stat -Lc '%d:%i:%u:%a' -- "/proc/self/fd/${fd}" 2>/dev/null || true)"
    [[ "${actual}" == "${expected}" ]]
}

f284b_parent_identity()
{
    local fd="${1:-}" device="${2:-}" inode="${3:-}"
    f284b_fd_is_valid "${fd}" || return 1
    [[ "${device}" =~ ^[0-9]+$ &&
        "${inode}" =~ ^[1-9][0-9]*$ ]] || return 1
    stat -Lc '%d:%i:%u:%a' -- "/proc/self/fd/${fd}" 2>/dev/null |
        grep -qx "${device}:${inode}:$(id -u):700"
}

f284b_bind_parent_tokens()
{
    # The outer scope boundary cannot transport arbitrary caller FDs through
    # a user manager. It therefore binds only immutable directory identity
    # tokens; the authenticated inner owner reopens both parents with
    # O_NOFOLLOW and compares these tokens before creating any root.
    local capture_parent="${1:-}" runtime_parent="${2:-}" path prefix identity io_tool
    local device_var inode_var uid_var mode_var prior_device prior_inode prior_uid prior_mode
    io_tool="${F284B_DESCRIPTOR_IO_PATH:-}"
    [[ -n "${io_tool}" && -n "${F284B_DESCRIPTOR_IO_FD:-}" ]] || return 1
    f284b_validate_held_source_path "${io_tool}" "${F284B_DESCRIPTOR_IO_FD}" \
        "${F284B_DESCRIPTOR_IO_IDENTITY:-}" "${F284B_DESCRIPTOR_IO_SIZE:-}" \
        "${F284B_DESCRIPTOR_IO_SHA256:-}" || return 1
    for prefix in CAPTURE RUNTIME; do
        if [[ "${prefix}" == CAPTURE ]]; then path="${capture_parent}"; else path="${runtime_parent}"; fi
        [[ "${path}" == /* && "${path}" != /proc/self/fd/* ]] || return 1
        identity="$(f284b_run_python_helper DESCRIPTOR_IO --path "${io_tool}" directory-identity --path "${path}" \
            --uid "$(id -u)" --mode 700 2>/dev/null || true)"
        [[ "${identity}" =~ ^[0-9]+:[0-9]+:$(id -u):700$ ]] || return 1
        device_var="F284B_${prefix}_PARENT_DEVICE"
        inode_var="F284B_${prefix}_PARENT_INODE"
        uid_var="F284B_${prefix}_PARENT_UID"
        mode_var="F284B_${prefix}_PARENT_MODE"
        prior_device="${!device_var:-}"; prior_inode="${!inode_var:-}"
        prior_uid="${!uid_var:-}"; prior_mode="${!mode_var:-}"
        # A second bind is a revalidation, never an opportunity to bless a
        # replacement occupying the public parent pathname.  This also
        # handles capture_parent == runtime_parent independently: both role
        # tuples are recorded and each must remain the same identity.
        if [[ -n "${prior_device}${prior_inode}${prior_uid}${prior_mode}" ]]; then
            [[ "${prior_device}" == "${identity%%:*}" ]] || return 1
            local tail="${identity#*:}"
            [[ "${prior_inode}" == "${tail%%:*}" &&
                "${prior_uid}" == "$(id -u)" && "${prior_mode}" == 700 ]] || return 1
        else
            printf -v "${device_var}" '%s' "${identity%%:*}"
            local tail="${identity#*:}"
            printf -v "${inode_var}" '%s' "${tail%%:*}"
            printf -v "${uid_var}" '%s' "$(id -u)"
            printf -v "${mode_var}" '%s' 700
            export "${device_var}" "${inode_var}" "${uid_var}" "${mode_var}"
        fi
    done
}

f284b_bind_descriptor_contract()
{
    # Mirror the v6/v7 descriptor contract before any scanner/cleanup call.
    # Every path is derived from a held FD and every identity is retained as
    # a scalar checked against /proc/<supervisor>/fd/<fd> by the shared
    # observer functions.  This is intentionally explicit rather than
    # relying on a public runtime-root pathname.
    local runtime_fd="${1:-}" capture_fd="${2:-}" data_fd="${3:-}" prefix_fd="${4:-}"
    local runtime_identity="${5:-}" capture_identity="${6:-}" data_identity prefix_identity
    f284b_descriptor_identity "${runtime_fd}" "${runtime_identity}" || return 1
    f284b_descriptor_identity "${capture_fd}" "${capture_identity}" || return 1
    data_identity="$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/${data_fd}" 2>/dev/null || true)"
    prefix_identity="$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/${prefix_fd}" 2>/dev/null || true)"
    [[ "${data_identity}" =~ ^[0-9]+:[0-9]+:$(id -u):700$ &&
        "${prefix_identity}" =~ ^[0-9]+:[0-9]+:$(id -u):700$ ]] || return 1
    local supervisor_pid="$$"
    [[ "${supervisor_pid}" =~ ^[1-9][0-9]*$ ]] || return 1
    OBSERVER_DESCRIPTOR_BOUND_ROOTS=1
    OBSERVER_DESCRIPTOR_SUPERVISOR_PID="${supervisor_pid}"
    OBSERVER_DESCRIPTOR_RUNTIME_FD="${runtime_fd}"
    OBSERVER_DESCRIPTOR_RUNTIME_DEVICE="${runtime_identity%%:*}"
    OBSERVER_DESCRIPTOR_RUNTIME_INODE="${runtime_identity#*:}"; OBSERVER_DESCRIPTOR_RUNTIME_INODE="${OBSERVER_DESCRIPTOR_RUNTIME_INODE%%:*}"
    OBSERVER_DESCRIPTOR_RUNTIME_ROOT="/proc/${supervisor_pid}/fd/${runtime_fd}"
    OBSERVER_DESCRIPTOR_DATA_FD="${data_fd}"
    OBSERVER_DESCRIPTOR_DATA_DEVICE="${data_identity%%:*}"
    OBSERVER_DESCRIPTOR_DATA_INODE="${data_identity#*:}"; OBSERVER_DESCRIPTOR_DATA_INODE="${OBSERVER_DESCRIPTOR_DATA_INODE%%:*}"
    OBSERVER_DESCRIPTOR_DATA_PATH="/proc/${supervisor_pid}/fd/${runtime_fd}/compatdata"
    OBSERVER_DESCRIPTOR_PREFIX_FD="${prefix_fd}"
    OBSERVER_DESCRIPTOR_PREFIX_DEVICE="${prefix_identity%%:*}"
    OBSERVER_DESCRIPTOR_PREFIX_INODE="${prefix_identity#*:}"; OBSERVER_DESCRIPTOR_PREFIX_INODE="${OBSERVER_DESCRIPTOR_PREFIX_INODE%%:*}"
    OBSERVER_DESCRIPTOR_PREFIX_PATH="/proc/${supervisor_pid}/fd/${runtime_fd}/compatdata/pfx"
    OBSERVER_DESCRIPTOR_CAPTURE_FD="${capture_fd}"
    OBSERVER_DESCRIPTOR_CAPTURE_DEVICE="${capture_identity%%:*}"
    OBSERVER_DESCRIPTOR_CAPTURE_INODE="${capture_identity#*:}"; OBSERVER_DESCRIPTOR_CAPTURE_INODE="${OBSERVER_DESCRIPTOR_CAPTURE_INODE%%:*}"
    OBSERVER_DESCRIPTOR_CAPTURE_ROOT="/proc/${supervisor_pid}/fd/${capture_fd}"
    OBSERVER_DESCRIPTOR_PUBLIC_RUNTIME_ROOT="${runtime_parent:-}"
    OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD="${runtime_fd}"
    OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE="${OBSERVER_DESCRIPTOR_RUNTIME_DEVICE}"
    OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE="${OBSERVER_DESCRIPTOR_RUNTIME_INODE}"
    OBSERVER_PREFIX_RUNTIME_ROOT="${OBSERVER_DESCRIPTOR_RUNTIME_ROOT}"
    OBSERVER_PREFIX_DATA_PATH="${OBSERVER_DESCRIPTOR_DATA_PATH}"
    OBSERVER_PREFIX_PATH="${OBSERVER_DESCRIPTOR_PREFIX_PATH}"
    export OBSERVER_DESCRIPTOR_BOUND_ROOTS OBSERVER_DESCRIPTOR_SUPERVISOR_PID \
        OBSERVER_DESCRIPTOR_RUNTIME_FD OBSERVER_DESCRIPTOR_RUNTIME_DEVICE OBSERVER_DESCRIPTOR_RUNTIME_INODE \
        OBSERVER_DESCRIPTOR_RUNTIME_ROOT OBSERVER_DESCRIPTOR_DATA_FD OBSERVER_DESCRIPTOR_DATA_DEVICE \
        OBSERVER_DESCRIPTOR_DATA_INODE OBSERVER_DESCRIPTOR_DATA_PATH OBSERVER_DESCRIPTOR_PREFIX_FD \
        OBSERVER_DESCRIPTOR_PREFIX_DEVICE OBSERVER_DESCRIPTOR_PREFIX_INODE OBSERVER_DESCRIPTOR_PREFIX_PATH \
        OBSERVER_DESCRIPTOR_CAPTURE_FD OBSERVER_DESCRIPTOR_CAPTURE_DEVICE OBSERVER_DESCRIPTOR_CAPTURE_INODE \
        OBSERVER_DESCRIPTOR_CAPTURE_ROOT OBSERVER_DESCRIPTOR_PUBLIC_RUNTIME_ROOT \
        OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE \
        OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE OBSERVER_PREFIX_RUNTIME_ROOT OBSERVER_PREFIX_DATA_PATH \
        OBSERVER_PREFIX_PATH
    observer_prefix_scope_is_safe "${OBSERVER_DESCRIPTOR_RUNTIME_ROOT}" \
        "${OBSERVER_DESCRIPTOR_DATA_PATH}" "${OBSERVER_DESCRIPTOR_PREFIX_PATH}"
}

f284b_open_fresh_root()
{
    # Creation and first hold are relative to a held private parent. The
    # helper returns the creation identity; this shell opens the same leaf
    # with O_NOFOLLOW through /proc/self/fd and checks it again.
    local parent_fd="${1:-}" parent_device="${2:-}" parent_inode="${3:-}"
    local leaf="${4:-}" root_helper="${5:-}" expected
    [[ "${leaf}" =~ ^land-loaded-code-loaded-code-01-[A-Za-z0-9][A-Za-z0-9_-]*$ ]] || return 1
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]]; then
        f284b_validate_project_helper_use ROOT_HELPER "${root_helper}" || return 1
    else
        [[ -f "${root_helper}" && ! -L "${root_helper}" ]] || return 1
    fi
    f284b_parent_identity "${parent_fd}" "${parent_device}" "${parent_inode}" || return 1
    expected="$(f284b_run_python_helper ROOT_HELPER --path "${root_helper}" --create --parent-fd "${parent_fd}" \
        --parent-device "${parent_device}" --parent-inode "${parent_inode}" \
        --leaf "${leaf}" 2>/dev/null)" || return 1
    [[ "${expected}" =~ ^[0-9]+:[0-9]+:$(id -u):700$ ]] || return 1
    local held_fd
    eval "exec {held_fd}<\"/proc/self/fd/${parent_fd}/${leaf}\"" || return 1
    f284b_descriptor_identity "${held_fd}" "${expected}" || {
        eval "exec {held_fd}<&-"
        return 1
    }
    F284B_NEW_ROOT_FD="${held_fd}"
    F284B_NEW_ROOT_IDENTITY="${expected}"
    export F284B_NEW_ROOT_FD F284B_NEW_ROOT_IDENTITY
}

f284b_copy_authenticated_fd()
{
    local source="${1:-}" destination_fd="${2:-}" destination_name="${3:-}"
    local expected_sha="${4:-}" expected_size="${5:-}" expected_source_mode="${6:-}"
    local expected_mode="${7:-700}" owner_class="${8:-user}" expected_uid
    local source_fd=-1 source_size source_sha source_before source_held source_after
    case "${owner_class}" in
        user) expected_uid="$(id -u)" ;;
        root) expected_uid=0 ;;
        *) return 1 ;;
    esac
    [[ "${destination_name}" =~ ^[A-Za-z0-9._/-]+$ &&
        "${expected_sha}" =~ ^[0-9a-f]{64}$ &&
        "${expected_size}" =~ ^[1-9][0-9]*$ && "${expected_source_mode}" =~ ^[0-7]+$ ]] || return 1
    [[ -f "${source}" && ! -L "${source}" ]] || return 1
    source_before="$(stat -Lc '%s:%u:%a:%d:%i' -- "${source}" 2>/dev/null || true)"
    [[ "${source_before}" =~ ^[1-9][0-9]*:${expected_uid}:${expected_source_mode}:[0-9]+:[0-9]+$ ]] || return 1
    exec {source_fd}<"${source}" || return 1
    source_held="$(stat -Lc '%s:%u:%a:%d:%i' -- "/proc/self/fd/${source_fd}" 2>/dev/null || true)"
    source_after="$(stat -Lc '%s:%u:%a:%d:%i' -- "${source}" 2>/dev/null || true)"
    [[ "${source_held}" == "${source_before}" &&
        "${source_after}" == "${source_before}" && ! -L "${source}" ]] || {
        eval "exec {source_fd}<&-"
        return 1
    }
    source_size="$(stat -Lc '%s' -- "/proc/self/fd/${source_fd}" 2>/dev/null || true)"
    source_sha="$(sha256sum -- "/proc/self/fd/${source_fd}" 2>/dev/null | awk '{print $1}')"
    [[ "${source_size}" == "${expected_size}" && "${source_sha}" == "${expected_sha}" &&
        "$(stat -Lc '%u' -- "/proc/self/fd/${source_fd}")" == "${expected_uid}" &&
        "$(stat -Lc '%a' -- "/proc/self/fd/${source_fd}")" == "${expected_source_mode}" ]] || {
        eval "exec {source_fd}<&-"
        return 1
    }
    # The descriptor broker performs component-by-component O_NOFOLLOW
    # walking and O_EXCL creation.  No shell redirection or slash pathname is
    # used for the destination after the source descriptor is authenticated.
    local project_root="${F284B_PROJECT_ROOT:-$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)}"
    local io_tool="${F284B_DESCRIPTOR_IO_PATH:-${project_root}/tools/f284b_descriptor_io.py}"
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]]; then
        f284b_validate_project_helper_use DESCRIPTOR_IO "${io_tool}" || {
            eval "exec {source_fd}<&-"; return 1
        }
    elif [[ ! -f "${io_tool}" || -L "${io_tool}" ]]; then
        eval "exec {source_fd}<&-"
        return 1
    fi
    f284b_run_python_helper DESCRIPTOR_IO --path "${io_tool}" copy --source-fd "${source_fd}" \
        --destination-fd "${destination_fd}" --name "${destination_name}" \
        --sha256 "${expected_sha}" --size "${expected_size}" \
        --source-mode "${expected_source_mode}" --destination-mode "${expected_mode}" \
        --uid "${expected_uid}" || {
        eval "exec {source_fd}<&-"
        return 1
    }
    eval "exec {source_fd}<&-"
    return 0
}

f284b_mkdir_descriptor()
{
    local destination_fd="${1:-}" name="${2:-}" mode="${3:-700}"
    local project_root="${F284B_PROJECT_ROOT:-$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)}"
    local io_tool="${F284B_DESCRIPTOR_IO_PATH:-${project_root}/tools/f284b_descriptor_io.py}"
    f284b_fd_is_valid "${destination_fd}" || { printf 'f284c-mkdir-fd-invalid=%s\n' "${destination_fd}"; return 1; }
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]]; then
        f284b_validate_project_helper_use DESCRIPTOR_IO "${io_tool}" || { printf '%s\n' 'f284c-mkdir-io-invalid'; return 1; }
    else
        [[ -f "${io_tool}" && ! -L "${io_tool}" ]] || { printf '%s\n' 'f284c-mkdir-io-path-invalid'; return 1; }
    fi
    if ! f284b_run_python_helper DESCRIPTOR_IO --path "${io_tool}" mkdir --destination-fd "${destination_fd}" \
        --name "${name}" --mode "${mode}"; then
        return 1
    fi
}

f284b_collect_bounded_log()
{
    # Native log collection is descriptor-rooted and bounded. The source is
    # held for the whole copy; only an owner-only regular log is admitted.
    local source="${1:-}" capture_fd="${2:-}" name="${3:-GrassOracle.raw.log}"
    local source_fd=-1 output_fd=-1 identity bytes output_size source_before source_held source_after
    [[ "${name}" =~ ^[A-Za-z0-9._-]+$ ]] || return 1
    if [[ "${F284B_DESCRIPTOR_MODE:-0}" == 1 ]]; then
        [[ "${source}" == /proc/self/fd/${F284B_RUNTIME_FD:-}/compatdata/* ]] || return 1
        f284b_descriptor_identity "${F284B_RUNTIME_FD:-}" "${F284B_RUNTIME_IDENTITY:-}" || return 1
    else
        [[ -f "${source}" && ! -L "${source}" ]] || return 1
    fi
    source_before="$(stat -Lc '%s:%u:%a:%d:%i' -- "${source}" 2>/dev/null || true)"
    [[ "${source_before}" =~ ^[1-9][0-9]*:$(id -u):600:[0-9]+:[0-9]+$ ]] || return 1
    exec {source_fd}<"${source}" || return 1
    source_held="$(stat -Lc '%s:%u:%a:%d:%i' -- "/proc/self/fd/${source_fd}" 2>/dev/null || true)"
    source_after="$(stat -Lc '%s:%u:%a:%d:%i' -- "${source}" 2>/dev/null || true)"
    [[ "${source_held}" == "${source_before}" &&
        "${source_after}" == "${source_before}" && ! -L "${source}" ]] || {
        eval "exec {source_fd}<&-"; return 1
    }
    identity="$(stat -Lc '%s:%u:%a' -- "/proc/self/fd/${source_fd}" 2>/dev/null || true)"
    [[ "${identity}" =~ ^[1-9][0-9]*:$(id -u):600$ ]] || {
        eval "exec {source_fd}<&-"; return 1
    }
    bytes="${identity%%:*}"
    (( bytes <= 262144 )) || { eval "exec {source_fd}<&-"; return 1; }
    set -o noclobber
    eval "exec {output_fd}>\"/proc/self/fd/${capture_fd}/${name}\"" || {
        set +o noclobber; eval "exec {source_fd}<&-"; return 1
    }
    set +o noclobber
    dd if="/proc/self/fd/${source_fd}" of="/proc/self/fd/${output_fd}" \
        bs=65536 count=$(( (bytes + 65535) / 65536 )) status=none 2>/dev/null || {
        eval "exec {output_fd}>&-"; eval "exec {source_fd}<&-"; return 1
    }
    output_size="$(stat -Lc '%s:%u:%a' -- "/proc/self/fd/${output_fd}" 2>/dev/null || true)"
    eval "exec {output_fd}>&-"; eval "exec {source_fd}<&-"
    [[ "${output_size}" == "${bytes}:$(id -u):600" ]]
}

f284b_hold_authenticated_source()
{
    local source="${1:-}" expected_sha="${2:-}" expected_mode="${3:-755}" expected_size="${4:-}"
    local owner_class="${5:-user}" expected_uid fd=-1 identity actual_sha before after
    case "${owner_class}" in
        user) expected_uid="$(id -u)" ;;
        root) expected_uid=0 ;;
        *) return 1 ;;
    esac
    [[ "${source}" == /* && -f "${source}" && ! -L "${source}" &&
        "$(realpath -e -- "${source}" 2>/dev/null || true)" == "${source}" &&
        "${expected_sha}" =~ ^[0-9a-f]{64}$ ]] || return 1
    before="$(stat -Lc '%s:%u:%a:%d:%i' -- "${source}" 2>/dev/null || true)"
    [[ "${before}" =~ ^${expected_size:-[1-9][0-9]*}:${expected_uid}:${expected_mode}:[0-9]+:[0-9]+$ ]] || return 1
    exec {fd}<"${source}" || return 1
    identity="$(stat -Lc '%s:%u:%a:%d:%i' -- "/proc/self/fd/${fd}" 2>/dev/null || true)"
    actual_sha="$(sha256sum -- "/proc/self/fd/${fd}" 2>/dev/null | awk '{print $1}')"
    after="$(stat -Lc '%s:%u:%a:%d:%i' -- "${source}" 2>/dev/null || true)"
    [[ "${identity}" =~ ^${expected_size:-[1-9][0-9]*}:${expected_uid}:${expected_mode}:[0-9]+:[0-9]+$ &&
        "${identity}" == "${before}" && "${after}" == "${before}" && ! -L "${source}" &&
        "$(realpath -e -- "${source}" 2>/dev/null || true)" == "${source}" &&
        "${actual_sha}" == "${expected_sha}" ]] || {
        eval "exec {fd}<&-"; return 1
    }
    F284B_HELD_SOURCE_FD="${fd}"
    F284B_HELD_SOURCE_SIZE="${identity%%:*}"
    F284B_HELD_SOURCE_OWNER_CLASS="${owner_class}"
    export F284B_HELD_SOURCE_FD F284B_HELD_SOURCE_SIZE F284B_HELD_SOURCE_OWNER_CLASS
}

f284b_hold_manifest_source()
{
    # The manifest is data authenticated by the packet, not a recursively
    # pinned executable.  Bind its complete bytes at this boundary and pass
    # that digest to the held packet; a same-inode edit after this hold is
    # rejected by the packet before it can bless any manifest values.
    local source="${1:-}" fd=-1 before after identity actual_sha
    [[ "${source}" == /* && -f "${source}" && ! -L "${source}" &&
        "$(realpath -e -- "${source}" 2>/dev/null || true)" == "${source}" ]] || return 1
    before="$(stat -Lc '%s:%u:%a:%d:%i' -- "${source}" 2>/dev/null || true)"
    [[ "${before}" =~ ^9976:$(id -u):644:[0-9]+:[0-9]+$ ]] || return 1
    exec {fd}<"${source}" || return 1
    identity="$(stat -Lc '%s:%u:%a:%d:%i' -- "/proc/self/fd/${fd}" 2>/dev/null || true)"
    actual_sha="$(sha256sum -- "/proc/self/fd/${fd}" 2>/dev/null | awk '{print $1}')"
    after="$(stat -Lc '%s:%u:%a:%d:%i' -- "${source}" 2>/dev/null || true)"
    [[ "${identity}" == "${before}" && "${after}" == "${before}" &&
        "$(realpath -e -- "${source}" 2>/dev/null || true)" == "${source}" &&
        "${actual_sha}" =~ ^[0-9a-f]{64}$ ]] || {
        eval "exec {fd}<&-"
        return 1
    }
    F284B_HELD_SOURCE_FD="${fd}"
    F284B_HELD_SOURCE_SIZE=9976
    F284B_HELD_SOURCE_SHA256="${actual_sha}"
    F284B_HELD_SOURCE_OWNER_CLASS=user
    export F284B_HELD_SOURCE_FD F284B_HELD_SOURCE_SIZE F284B_HELD_SOURCE_SHA256 F284B_HELD_SOURCE_OWNER_CLASS
}

f284b_validate_future_source()
{
    local source="${1:-}" expected_sha="${2:-}" expected_mode="${3:-}" expected_size="${4:-}"
    local owner_class="${5:-user}" fd
    [[ "${source}" == /* && ! -L "${source}" &&
        "$(realpath -e -- "${source}" 2>/dev/null || true)" == "${source}" ]] || return 1
    f284b_hold_authenticated_source "${source}" "${expected_sha}" "${expected_mode}" \
        "${expected_size}" "${owner_class}" || return 1
    fd="${F284B_HELD_SOURCE_FD}"
    eval "exec {fd}<&-"
}

f284b_validate_future_args()
{
    # The vector is deliberately closed and positional.  The public wrapper
    # passes it unchanged through observer_scope_bootstrap; no future gate
    # flip can turn a placeholder/partial argv into a launch.
    [[ "$#" == 34 ]] || return 1
    local root="$1" role="$2" capture_parent="$3" capture_leaf="$4"
    local runtime_parent="$5" runtime_leaf="$6" root_helper="$7"
    local loader="$8" loader_sha="$9" game_exe="${10}" game_sha="${11}"
    local proton="${12}" proton_sha="${13}" gamescope="${14}" gamescope_sha="${15}"
    local dll="${16}" dll_sha="${17}" address="${18}" address_sha="${19}"
    local outcome_writer="${20}" lifecycle_writer="${21}" normalizer="${22}"
    local steam64="${23}" steam64_sha="${24}" steam32="${25}" steam32_sha="${26}"
    local wine64="${27}" wine64_sha="${28}" wineserver="${29}" wineserver_sha="${30}"
    local ntdll_unix="${31}" ntdll_unix_sha="${32}" ntdll_windows="${33}" ntdll_windows_sha="${34}"
    [[ "${role}" == loaded-code-01 && -d "${root}" && ! -L "${root}" &&
        "$(realpath -e -- "${root}" 2>/dev/null || true)" == "${root}" ]] || return 1
    [[ "${capture_parent}" == /* && "${runtime_parent}" == /* &&
        "${capture_leaf}" == land-loaded-code-loaded-code-01-* &&
        "${runtime_leaf}" == "${capture_leaf}" ]] || return 1
    [[ "${root_helper}" == "${root}/tools/hold_land_texture_root.py" &&
        "${outcome_writer}" == "${root}/tools/write_loaded_code_attestation_runner_outcome.py" &&
        "${lifecycle_writer}" == "${root}/tools/write_loaded_code_attestation_lifecycle.py" &&
        "${normalizer}" == "${root}/tools/normalize_loaded_code_attestation_v8.py" ]] || return 1
    local helper
    for helper in "${root_helper}" "${outcome_writer}" "${lifecycle_writer}" "${normalizer}"; do
        [[ "${helper}" == /* && -f "${helper}" && ! -L "${helper}" &&
            "$(realpath -e -- "${helper}" 2>/dev/null || true)" == "${helper}" ]] || return 1
    done
    # Authenticate every input before either fresh root is made.  Supplied
    # hashes are not caller authority: these constants are the reviewed
    # F-284B manifest identities. The source owner class is explicit:
    # Gamescope is the pinned root-owned host binary; all private runtime
    # inputs are user-owned.
    [[ "${loader_sha}" == 730c2743f6871fbaeb8606c1d3b7a55feca045c3d74858a41b0c6d03cd989fbc &&
        "${game_sha}" == c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9 &&
        "${proton_sha}" == f07e19d289a4c7a1a9047bb123a2f630b54ceef1ee2ba0d96d1990a68055635e &&
        "${gamescope_sha}" == b08862cc5da88a4b46f4364623f5dbfc67f5250bad622b80aac9b967048e5082 &&
        "${dll_sha}" == 3747bfcddc61bdcf8c1fd4010ff8a927f5a46056fb0ad9887514e3d731441f1b &&
        "${address_sha}" == c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452 &&
        "${steam64_sha}" == abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7 &&
        "${steam32_sha}" == 79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b &&
        "${wine64_sha}" == 0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35 &&
        "${wineserver_sha}" == e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149 &&
        "${ntdll_unix_sha}" == fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3 &&
        "${ntdll_windows_sha}" == 99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f ]] || return 1
    f284b_validate_future_source "${loader}" "${loader_sha}" 644 225792 user || return 1
    f284b_validate_future_source "${game_exe}" "${game_sha}" 755 37157144 user || return 1
    f284b_validate_future_source "${proton}" "${proton_sha}" 755 88099 user || return 1
    f284b_validate_future_source "${gamescope}" "${gamescope_sha}" 755 3396272 root || return 1
    f284b_validate_future_source "${dll}" "${dll_sha}" 755 1527296 user || return 1
    f284b_validate_future_source "${address}" "${address_sha}" 644 795129 user || return 1
    f284b_validate_future_source "${steam64}" "${steam64_sha}" 755 46520512 user || return 1
    f284b_validate_future_source "${steam32}" "${steam32_sha}" 755 48880896 user || return 1
    f284b_validate_future_source "${wine64}" "${wine64_sha}" 755 16904 user || return 1
    f284b_validate_future_source "${wineserver}" "${wineserver_sha}" 755 729712 user || return 1
    f284b_validate_future_source "${ntdll_unix}" "${ntdll_unix_sha}" 555 725048 user || return 1
    f284b_validate_future_source "${ntdll_windows}" "${ntdll_windows_sha}" 555 1121318 user || return 1
}

f284b_verify_staged_entry()
{
    local root_fd="${1:-}" name="${2:-}" kind="${3:-file}" mode="${4:-}" size="${5:-0}" sha="${6:-}"
    local io_tool="/proc/self/fd/${F284B_DESCRIPTOR_IO_FD:-}"
    f284b_fd_is_valid "${root_fd}" || return 1
    [[ "${kind}" == file || "${kind}" == directory ]] || return 1
    f284b_validate_project_helper_use DESCRIPTOR_IO "${io_tool}" || return 1
    if [[ "${kind}" == file ]]; then
        f284b_run_python_helper DESCRIPTOR_IO --path "${io_tool}" verify --root-fd "${root_fd}" --name "${name}" \
            --kind file --uid "$(id -u)" --mode "${mode}" --size "${size}" --sha256 "${sha}"
    else
        f284b_run_python_helper DESCRIPTOR_IO --path "${io_tool}" verify --root-fd "${root_fd}" --name "${name}" \
            --kind directory --uid "$(id -u)" --mode "${mode}"
    fi
}

f284b_verify_staged_surface()
{
    local runtime_fd="${1:-}" overlay_fd="${2:-}" path
    f284b_verify_staged_entry "${runtime_fd}" game-overlay directory 700 || return 1
    for path in compatdata compatdata/pfx home \
        compatdata/pfx/drive_c compatdata/pfx/drive_c/users \
        compatdata/pfx/drive_c/users/steamuser \
        compatdata/pfx/drive_c/users/steamuser/Documents \
        "compatdata/pfx/drive_c/users/steamuser/Documents/My Games" \
        "compatdata/pfx/drive_c/users/steamuser/Documents/My Games/Skyrim.INI" \
        "compatdata/pfx/drive_c/users/steamuser/Documents/My Games/Skyrim.INI/SKSE"; do
        f284b_verify_staged_entry "${runtime_fd}" "${path}" directory 700 || return 1
    done
    for path in Data Data/SKSE Data/SKSE/Plugins; do
        f284b_verify_staged_entry "${overlay_fd}" "${path}" directory 700 || return 1
    done
    for path in steam-client steam-client/linux64 steam-client/linux32 steam-client/files \
        steam-client/files/bin steam-client/files/lib steam-client/files/lib/wine \
        steam-client/files/lib/wine/x86_64-unix steam-client/files/lib/wine/x86_64-windows; do
        f284b_verify_staged_entry "${runtime_fd}" "${path}" directory 700 || return 1
    done
    f284b_verify_staged_entry "${overlay_fd}" skse64_loader.exe file 700 225792 \
        730c2743f6871fbaeb8606c1d3b7a55feca045c3d74858a41b0c6d03cd989fbc || return 1
    f284b_verify_staged_entry "${overlay_fd}" SkyrimSE.exe file 700 37157144 \
        c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9 || return 1
    f284b_verify_staged_entry "${overlay_fd}" Data/SKSE/Plugins/GrassOracle.dll file 700 1527296 \
        3747bfcddc61bdcf8c1fd4010ff8a927f5a46056fb0ad9887514e3d731441f1b || return 1
    f284b_verify_staged_entry "${overlay_fd}" Data/SKSE/Plugins/versionlib-1-6-1170-0.bin file 600 795129 \
        c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452 || return 1
    f284b_verify_staged_entry "${runtime_fd}" steam-client/linux64/steamclient.so file 755 46520512 \
        abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7 || return 1
    f284b_verify_staged_entry "${runtime_fd}" steam-client/linux32/steamclient.so file 755 48880896 \
        79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b || return 1
    f284b_verify_staged_entry "${runtime_fd}" steam-client/files/bin/wine64 file 755 16904 \
        0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35 || return 1
    f284b_verify_staged_entry "${runtime_fd}" steam-client/files/bin/wineserver file 755 729712 \
        e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149 || return 1
    f284b_verify_staged_entry "${runtime_fd}" steam-client/files/lib/wine/x86_64-unix/ntdll.so file 555 725048 \
        fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3 || return 1
    f284b_verify_staged_entry "${runtime_fd}" steam-client/files/lib/wine/x86_64-windows/ntdll.dll file 555 1121318 \
        99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f || return 1
}

f284b_revalidate_overlay()
{
    local runtime_fd="${1:-}" overlay_name="${2:-game-overlay}"
    local overlay_fd
    f284b_fd_is_valid "${runtime_fd}" || return 1
    [[ "${overlay_name}" == game-overlay ]] || return 1
    eval "exec {overlay_fd}<\"/proc/self/fd/${runtime_fd}/${overlay_name}\"" || return 1
    f284b_descriptor_identity "${overlay_fd}" "${F284B_OVERLAY_IDENTITY:-}" || {
        eval "exec {overlay_fd}<&-"; return 1
    }
    F284B_OVERLAY_FD="${overlay_fd}"
    export F284B_OVERLAY_FD
}

f284b_publish_runner_and_lifecycle()
{
    # Publication is terminal-first. Both writers use the held capture FD,
    # O_EXCL, and owner/mode checks; lifecycle is attempted only after the
    # outcome writer succeeds. The second argument is the identity captured
    # when the directory was held. A public capture pathname is intentionally
    # not accepted or consulted: the FD is the sole publication authority.
    local capture_fd="${1:-}" capture_identity="${2:-}" outcome_writer="${3:-}"
    local lifecycle_writer="${4:-}" child_status="${5:-failed}" child_exit="${6:-null}"
    local cleanup_status="${7:-failed}" survivor_count="${8:-1}"
    local failure="${9:-setup-refused}" terminal_status="${10:-malformed}"
    local outcome_path lifecycle_path
    f284b_fd_is_valid "${capture_fd}" || return 1
    [[ "${capture_identity}" =~ ^[0-9]+:[0-9]+:$(id -u):700$ ]] || return 1
    [[ "${terminal_status}" == complete || "${terminal_status}" == refused ||
        "${terminal_status}" == malformed ]] || return 1
    f284b_descriptor_identity "${capture_fd}" "${capture_identity}" || return 1
    f284b_validate_project_helper_use OUTCOME_WRITER "${outcome_writer}" || return 1
    f284b_validate_project_helper_use LIFECYCLE_WRITER "${lifecycle_writer}" || return 1
    outcome_path="/proc/self/fd/${capture_fd}/LoadedCodeRunnerTerminal.json"
    lifecycle_path="/proc/self/fd/${capture_fd}/LoadedCodeLifecycle.json"
    f284b_run_python_helper OUTCOME_WRITER --path "${outcome_writer}" --output "${outcome_path}" --directory-fd "${capture_fd}" \
        --role loaded-code-01 --child-status "${child_status}" --child-exit-status "${child_exit}" \
        --failure "${failure}" --cleanup-status "${cleanup_status}" \
        --survivor-count "${survivor_count}" --terminal-status "${terminal_status}" || return 1
    f284b_descriptor_identity "${capture_fd}" "${capture_identity}" || return 1
    [[ -f "${outcome_path}" && ! -L "${outcome_path}" ]] || return 1
    f284b_run_python_helper LIFECYCLE_WRITER --path "${lifecycle_writer}" --output "${lifecycle_path}" --directory-fd "${capture_fd}" \
        --role loaded-code-01 --terminal-status "${terminal_status}" --child-status "${child_status}" \
        --child-exit-status "${child_exit}" --cleanup-status "${cleanup_status}" \
        --retention-status retained-verified --survivor-count "${survivor_count}" || return 1
    f284b_descriptor_identity "${capture_fd}" "${capture_identity}" || return 1
    [[ -f "${lifecycle_path}" && ! -L "${lifecycle_path}" ]]
}

f284b_publish_runner_only()
{
    # A durable native terminal followed by envelope/publication failure is
    # an incomplete publication transaction. Preserve a typed runner failure
    # and the native terminal status, but never synthesize a lifecycle pair.
    local capture_fd="${1:-}" capture_identity="${2:-}" outcome_writer="${3:-}"
    local child_status="${4:-failed}" child_exit="${5:-null}" cleanup_status="${6:-failed}"
    local survivor_count="${7:-1}" failure="${8:-publication-failed}" terminal_status="${9:-malformed}"
    local outcome_path
    f284b_fd_is_valid "${capture_fd}" || return 1
    [[ "${capture_identity}" =~ ^[0-9]+:[0-9]+:$(id -u):700$ &&
        ( "${terminal_status}" == complete || "${terminal_status}" == refused ||
          "${terminal_status}" == malformed ) ]] || return 1
    f284b_descriptor_identity "${capture_fd}" "${capture_identity}" || return 1
    f284b_validate_project_helper_use OUTCOME_WRITER "${outcome_writer}" || return 1
    outcome_path="/proc/self/fd/${capture_fd}/LoadedCodeRunnerTerminal.json"
    f284b_run_python_helper OUTCOME_WRITER --path "${outcome_writer}" --output "${outcome_path}" --directory-fd "${capture_fd}" \
        --role loaded-code-01 --child-status "${child_status}" --child-exit-status "${child_exit}" \
        --failure "${failure}" --cleanup-status "${cleanup_status}" \
        --survivor-count "${survivor_count}" --terminal-status "${terminal_status}" || return 1
    f284b_descriptor_identity "${capture_fd}" "${capture_identity}" || return 1
    [[ -f "${outcome_path}" && ! -L "${outcome_path}" ]]
}

f284b_publish_failure_after_cleanup()
{
    # This guarded fallback is called only after exactly-once cleanup. It
    # publishes malformed runner+lifecycle evidence when no native terminal
    # exists. If a native terminal is already durable, only the runner
    # failure is published, leaving lifecycle absent so publication integrity
    # cannot be mistaken for a coherent native result.
    local capture_fd="${F284B_CAPTURE_FD:-}" capture_identity="${F284B_CAPTURE_IDENTITY:-}"
    local outcome_writer="${F284B_OUTCOME_WRITER:-}" lifecycle_writer="${F284B_LIFECYCLE_WRITER:-}"
    local child_status="${F284B_CHILD_STATUS:-failed}" child_exit="${F284B_CHILD_EXIT:-null}"
    local cleanup_status="${F284B_CLEANUP_STATUS:-failed}" survivor_count="${F284B_SURVIVOR_COUNT:-1}"
    local failure="${F284B_FAILURE_REASON:-setup-refused}" terminal_path terminal_status=malformed
    f284b_fd_is_valid "${capture_fd}" || return 1
    f284b_descriptor_identity "${capture_fd}" "${capture_identity}" || return 1
    terminal_path="/proc/self/fd/${capture_fd}/LoadedCodeTerminal.json"
    if [[ -f "${terminal_path}" && ! -L "${terminal_path}" ]]; then
        terminal_status="$(python3 -I -c 'import json,sys; print(json.load(sys.stdin).get("status", "malformed"))' <"${terminal_path}" 2>/dev/null || true)"
        [[ "${terminal_status}" == complete || "${terminal_status}" == refused ]] || terminal_status=malformed
        f284b_publish_runner_only "${capture_fd}" "${capture_identity}" "${outcome_writer}" \
            "${child_status}" "${child_exit}" "${cleanup_status}" "${survivor_count}" \
            "${failure}" "${terminal_status}"
    else
        f284b_publish_runner_and_lifecycle "${capture_fd}" "${capture_identity}" \
            "${outcome_writer}" "${lifecycle_writer}" "${child_status}" "${child_exit}" \
            "${cleanup_status}" "${survivor_count}" "${failure}" malformed
    fi
}

f284b_cleanup_owned_processes()
{
    # This is the sole cleanup path for the future real child. The shared
    # state machine records the measured result; zero is never synthesized.
    if [[ "${F284B_CLEANUP_DONE:-0}" == 1 ]]; then
        [[ "${F284B_CLEANUP_STATUS:-failed}" == clean ]]
        return $?
    fi
    F284B_CLEANUP_DONE=1
    export F284B_CLEANUP_DONE
    local abnormal="${1:-1}" status=0
    observer_runner_cleanup "${abnormal}" || status=$?
    observer_prefix_scan || status=1
    F284B_SURVIVOR_COUNT="${#OBSERVER_PREFIX_IDENTITIES[@]}"
    F284B_CLEANUP_STATUS=failed
    if [[ "${status}" == 0 && "${F284B_SURVIVOR_COUNT}" == 0 ]]; then
        F284B_CLEANUP_STATUS=clean
    fi
    export F284B_SURVIVOR_COUNT F284B_CLEANUP_STATUS
    [[ "${F284B_CLEANUP_STATUS}" == clean ]]
}

f284b_admit_observer_scope()
{
    local runner_path="${1:-}" role="${2:-}" capture_path="${3:-}" runtime_path="${4:-}"
    shift 4
    [[ -f "${runner_path}" && ! -L "${runner_path}" &&
        "$(realpath -e -- "${runner_path}" 2>/dev/null || true)" == "${runner_path}" &&
        "${role}" == loaded-code-01 ]] || return 1
    if [[ "${OBSERVER_SCOPE_INNER:-0}" != 1 ]]; then
        # The shared bootstrap's service-side opener authenticates and holds
        # the exact public runner before Bash interprets it.  This is an
        # opt-in extension; v2-v7 callers leave these variables unset.
        [[ "${runner_path}" == /* && "${runner_path}" != /proc/self/fd/* ]] || return 1
        # The outer public runner has already passed the authenticated packet
        # preflight.  Read its exact regular-file identity here and pass that
        # digest/size to the service-side O_NOFOLLOW opener.  Keeping this
        # value out of this source file avoids a recursive runner/lifecycle
        # hash pair while still making a post-hash replacement fail closed.
        local runner_size="${F284B_RUNNER_SIZE:-}" runner_sha="${F284B_RUNNER_SHA256:-}"
        [[ "${runner_size}" =~ ^[1-9][0-9]{0,7}$ &&
            "${runner_sha}" =~ ^[0-9a-f]{64}$ ]] || return 1
        OBSERVER_AUTHENTICATED_SCRIPT_SHA256="${runner_sha}"
        OBSERVER_AUTHENTICATED_SCRIPT_SIZE="${runner_size}"
        export OBSERVER_AUTHENTICATED_SCRIPT_SHA256 OBSERVER_AUTHENTICATED_SCRIPT_SIZE
        # observer_scope_bootstrap re-executes the authenticated public
        # runner, never this source-only library, preserving its inner marker
        # and exact future argument vector.
        # The shared helper deliberately uses env -i. Carry the reviewed
        # token as a bounded argv field across that boundary, then let the
        # public runner install it only after validating OBSERVER_SCOPE_INNER.
        observer_scope_bootstrap "${runner_path}" --internal-future \
            OGC-F284B-LOADED-CODE-REVIEW-01 "$@" || return $?
        if [[ "${F284B_FIXTURE_MODE:-0}" == 1 ]]; then
            # A fixture bootstrap is an inert callback, so continue through
            # the same inner validation transition that systemd-run performs
            # by re-executing the public runner.
            OBSERVER_SCOPE_INNER=1
            observer_scope_validate_and_hold || return 1
            observer_enable_cgroup_scope || return 1
        fi
        return 0
    fi
    observer_scope_validate_and_hold || return 1
    observer_enable_cgroup_scope || return 1
}

f284b_future_real_launch()
{
    # Scope admission is deliberately first.  The user-manager service gets
    # an ordinary public runner argv; only that authenticated inner runner
    # then opens the shared lock and creates the descriptor owner. This keeps
    # caller /proc FDs out of the service boundary.
    [[ "${F284B_REAL_LAUNCH_GATE:-0}" == 1 && "$#" == 34 ]] || return 3
    local root="$1" capture_parent="$3" runtime_parent="$5"
    f284b_validate_future_args "$@" || return 1
    if [[ "${OBSERVER_SCOPE_INNER:-0}" != 1 ]]; then
        f284b_hold_project_helpers "${root}" || return 1
        f284b_source_reviewed_observers "${root}" || return 1
        f284b_bind_parent_tokens "${3}" "${5}" || return 1
        f284b_admit_observer_scope "${F284B_RUNNER_PATH:-${root}/scripts/run-oracle-loaded-code-attestation-isolated.sh}" \
            loaded-code-01 "${3}/${4}" "${5}/${6}" "$@"
        return $?
    fi
    f284b_hold_project_helpers "${root}" || return 1
    f284b_source_reviewed_observers "${root}" || return 1
    # The service-side public runner is the authenticated cgroup boundary.
    # Hold/validate it before the lock helper re-executes the owner shell.
    observer_scope_validate_and_hold || return 1
    observer_enable_cgroup_scope || return 1
    # The descriptor broker is invoked only inside the authenticated service.
    # It opens/flocks the canonical lock relative to its own O_NOFOLLOW parent
    # FD and transfers that FD plus an inherited lifecycle/io pair.
    local lifecycle_source="${root}/scripts/observer-loaded-code-attestation-f284b-lifecycle.sh"
    # f284b_hold_project_helpers above already retained the manifest-bound
    # descriptor-I/O executable and registered its FD in F284B_HELD_FDS.
    # Do not re-open it into F284B_HELD_SOURCE_FD: lock-exec deliberately
    # closes every descriptor outside that authenticated allowlist, so a
    # second unregistered hold would disappear before the continuation can
    # execute. Revalidate the registered descriptor at this consumption
    # boundary, then use that same held descriptor for both broker commands.
    local io_fd="${F284B_DESCRIPTOR_IO_FD:-}"
    local io_path="/proc/self/fd/${io_fd}"
    f284b_validate_held_source_path "${io_path}" "${io_fd}" \
        "${F284B_DESCRIPTOR_IO_IDENTITY:-}" \
        "${F284B_DESCRIPTOR_IO_SIZE:-}" \
        "${F284B_DESCRIPTOR_IO_SHA256:-}" || return 1
    f284b_run_python_helper DESCRIPTOR_IO --path "${io_path}" lock-exec --parent "${runtime_parent}" \
        --parent-device "${F284B_RUNTIME_PARENT_DEVICE}" --parent-inode "${F284B_RUNTIME_PARENT_INODE}" \
        --capture-parent "${capture_parent}" --capture-device "${F284B_CAPTURE_PARENT_DEVICE}" \
        --capture-inode "${F284B_CAPTURE_PARENT_INODE}" \
        --leaf .land-v2-native.lock -- /usr/bin/python3 -I "${io_path}" hold-exec \
        --path "${lifecycle_source}" \
        --sha256 "${F284B_LIFECYCLE_SHA256:-}" --size "${F284B_LIFECYCLE_SIZE:-}" \
        --mode 644 --uid "$(id -u)" --real-gate -- --f284b-lock-inner "$@"
}

f284b_future_real_launch_locked()
{
    # This function is reachable only from the authenticated lock-exec
    # continuation. The public runner's literal gate remains the outer
    # admission decision; this marker is not accepted by the public CLI.
    [[ "${F284B_LOCK_HELD:-0}" == 1 &&
        "${F284B_REAL_LAUNCH_GATE:-0}" == 1 ]] || return 3
    local root="$1" role="$2" capture_parent="$3" capture_leaf="$4"
    local runtime_parent="$5" runtime_leaf="$6" root_helper="$7"
    local loader="$8" loader_sha="$9" game_exe="${10}" game_sha="${11}"
    local proton="${12}" proton_sha="${13}" gamescope="${14}" gamescope_sha="${15}"
    local dll="${16}" dll_sha="${17}" address="${18}" address_sha="${19}"
    local outcome_writer="${20}" lifecycle_writer="${21}" normalizer="${22}"
    local steam64="${23}" steam64_sha="${24}" steam32="${25}" steam32_sha="${26}"
    local wine64="${27}" wine64_sha="${28}" wineserver="${29}" wineserver_sha="${30}"
    local ntdll_unix="${31}" ntdll_unix_sha="${32}" ntdll_windows="${33}" ntdll_windows_sha="${34}"
    local capture_fd runtime_fd parent_fd capture_parent_fd lock_fd launch_pid launch_starttime
    local runtime_identity capture_identity terminal_payload child_status=failed child_exit=null
    local runner_failure=none cleanup_abnormal=1 terminal_status
    F284B_PROJECT_ROOT="${root}"
    export F284B_PROJECT_ROOT
    f284b_validate_future_args "$@" || return 1
    [[ "${role}" == loaded-code-01 && "${F284B_REVIEW_TOKEN:-}" == OGC-F284B-LOADED-CODE-REVIEW-01 ]] || return 3
    f284b_hold_project_helpers "${root}" || return 1
    # Re-holding closes the inherited pre-lock helper set.  The descriptor
    # broker's continuation source is separate from that set and must be
    # closed explicitly before any child is created.
    f284b_close_continuation_source || return 1
    root_helper="/proc/self/fd/${F284B_ROOT_HELPER_FD}"
    outcome_writer="/proc/self/fd/${F284B_OUTCOME_WRITER_FD}"
    lifecycle_writer="/proc/self/fd/${F284B_LIFECYCLE_WRITER_FD}"
    normalizer="/proc/self/fd/${F284B_NORMALIZER_FD}"
    F284B_RUNNER_PATH="/proc/self/fd/${F284B_SHELL_RUNNER_FD}"
    export F284B_RUNNER_PATH
    f284b_source_reviewed_observers "${root}" || return 1
    f284b_validate_project_helper_use LAND_PRIVATE_ROOT \
        "/proc/self/fd/${F284B_LAND_PRIVATE_ROOT_FD}" || return 1
    source "/proc/self/fd/${F284B_LAND_PRIVATE_ROOT_FD}"

    # Shared v2/v6 identity: lock below runtime-private, never project root.
    # The descriptor broker created/opened and flocked this exact inode with
    # O_NOFOLLOW.  The shell never reopens the lock pathname.
    [[ "${capture_leaf}" == "${runtime_leaf}" ]] || return 1
    parent_fd="${F284B_PARENT_FD:-}"
    lock_fd="${F284B_LOCK_FD:-}"
    [[ "${F284B_RUNTIME_PARENT_FD:-}" == "${parent_fd}" ]] || return 1
    f284b_parent_identity "${parent_fd}" "${F284B_RUNTIME_PARENT_DEVICE:-}" \
        "${F284B_RUNTIME_PARENT_INODE:-}" || return 1
    f284b_fd_is_valid "${lock_fd}" || return 1
    local lock_identity lock_device lock_inode lock_uid lock_mode
    lock_identity="$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/${lock_fd}" 2>/dev/null || true)"
    IFS=: read -r lock_device lock_inode lock_uid lock_mode <<<"${lock_identity}"
    [[ "${F284B_LOCK_DEVICE:-}" =~ ^[0-9]+$ &&
        "${F284B_LOCK_INODE:-}" =~ ^[1-9][0-9]* &&
        "${lock_device}:${lock_inode}" == "${F284B_LOCK_DEVICE}:${F284B_LOCK_INODE}" &&
        "${lock_uid}" == "$(id -u)" && "${lock_mode}" =~ ^[0-7]+$ &&
        $((8#${lock_mode} & 18)) == 0 ]] || return 1
    observer_register_sensitive_fd "${lock_fd}" || return 1
    f284b_open_fresh_root "${parent_fd}" "${F284B_RUNTIME_PARENT_DEVICE}" \
        "${F284B_RUNTIME_PARENT_INODE}" "${runtime_leaf}" "${root_helper}" || return 1
    runtime_fd="${F284B_NEW_ROOT_FD}"; runtime_identity="${F284B_NEW_ROOT_IDENTITY}"
    F284B_RUNTIME_FD="${runtime_fd}" F284B_RUNTIME_IDENTITY="${runtime_identity}"
    export F284B_RUNTIME_FD F284B_RUNTIME_IDENTITY
    capture_parent_fd="${F284B_CAPTURE_PARENT_FD:-}"
    f284b_parent_identity "${capture_parent_fd}" "${F284B_CAPTURE_PARENT_DEVICE:-}" \
        "${F284B_CAPTURE_PARENT_INODE:-}" || return 1
    f284b_open_fresh_root "${capture_parent_fd}" "${F284B_CAPTURE_PARENT_DEVICE}" \
        "${F284B_CAPTURE_PARENT_INODE}" "${capture_leaf}" "${root_helper}" || return 1
    capture_fd="${F284B_NEW_ROOT_FD}"; capture_identity="${F284B_NEW_ROOT_IDENTITY}"
    f284b_descriptor_identity "${capture_fd}" "${capture_identity}" || return 1
    observer_register_sensitive_fd "${capture_fd}" || return 1
    observer_register_sensitive_fd "${runtime_fd}" || return 1
    observer_register_sensitive_fd "${parent_fd}" || return 1
    observer_register_sensitive_fd "${capture_parent_fd}" || return 1
    if [[ "${OBSERVER_CGROUP_DIR_FD:-}" =~ ^[0-9]+$ ]]; then
        observer_register_sensitive_fd "${OBSERVER_CGROUP_DIR_FD}" || return 1
    fi
    # Export only the authenticated descriptor identity and bounded writer
    # handles needed by the EXIT fallback. Local variables disappear before
    # an EXIT trap runs after this function returns.
    F284B_CAPTURE_FD="${capture_fd}" F284B_CAPTURE_IDENTITY="${capture_identity}"
    F284B_OUTCOME_WRITER="${outcome_writer}" F284B_LIFECYCLE_WRITER="${lifecycle_writer}"
    F284B_CHILD_STATUS=failed F284B_CHILD_EXIT=null F284B_FAILURE_REASON=setup-refused
    F284B_FAILURE_PUBLISHED=0
    export F284B_CAPTURE_FD F284B_CAPTURE_IDENTITY F284B_OUTCOME_WRITER F284B_LIFECYCLE_WRITER
    export F284B_CHILD_STATUS F284B_CHILD_EXIT F284B_FAILURE_REASON F284B_FAILURE_PUBLISHED
    F284B_CLEANUP_DONE=0 F284B_CLEANUP_STATUS=failed F284B_SURVIVOR_COUNT=1
    export F284B_CLEANUP_DONE F284B_CLEANUP_STATUS F284B_SURVIVOR_COUNT
    f284b_cleanup_on_exit()
    {
        local status=$?
        set +e
        f284b_cleanup_owned_processes 1 >/dev/null 2>&1 || true
        if [[ "${F284B_FAILURE_PUBLISHED:-0}" != 1 ]]; then
            F284B_FAILURE_PUBLISHED=1
            export F284B_FAILURE_PUBLISHED
            f284b_publish_failure_after_cleanup >/dev/null 2>&1 || true
        fi
        trap - EXIT INT TERM
        exit "${status}"
    }
    trap 'f284b_cleanup_on_exit' EXIT INT TERM

    # Descriptor-rooted overlay and private prefix are created before launch.
    # Each source is held, hashed, copied, and written with O_NOFOLLOW.
    f284b_mkdir_descriptor "${runtime_fd}" game-overlay 700 || return 1
    F284B_OVERLAY_IDENTITY="$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/${runtime_fd}/game-overlay")"
    f284b_revalidate_overlay "${runtime_fd}" || return 1
    observer_register_sensitive_fd "${F284B_OVERLAY_FD}" || return 1
    f284b_mkdir_descriptor "${runtime_fd}" compatdata 700 || return 1
    f284b_mkdir_descriptor "${runtime_fd}" compatdata/pfx 700 || return 1
    f284b_mkdir_descriptor "${runtime_fd}" home 700 || return 1
    runtime_root="/proc/self/fd/${runtime_fd}"
    prefix_root="/proc/self/fd/${runtime_fd}/compatdata"
    prefix_pfx="/proc/self/fd/${runtime_fd}/compatdata/pfx"
    OBSERVER_PREFIX_INITIALIZED=1
    local data_fd prefix_fd
    exec {data_fd}<"/proc/self/fd/${runtime_fd}/compatdata" || return 1
    exec {prefix_fd}<"/proc/self/fd/${runtime_fd}/compatdata/pfx" || return 1
    observer_register_sensitive_fd "${data_fd}" || return 1
    observer_register_sensitive_fd "${prefix_fd}" || return 1
    f284b_bind_descriptor_contract "${runtime_fd}" "${capture_fd}" \
        "${data_fd}" "${prefix_fd}" "${runtime_identity}" "${capture_identity}" || return 1
    f284b_mkdir_descriptor "${runtime_fd}" \
        "compatdata/pfx/drive_c/users/steamuser/Documents/My Games/Skyrim.INI/SKSE" 700 || return 1
    f284b_copy_authenticated_fd "${loader}" "${F284B_OVERLAY_FD}" skse64_loader.exe \
        "${loader_sha}" 225792 644 700 user || return 1
    f284b_copy_authenticated_fd "${game_exe}" "${F284B_OVERLAY_FD}" SkyrimSE.exe \
        "${game_sha}" 37157144 755 700 user || return 1
    f284b_mkdir_descriptor "${F284B_OVERLAY_FD}" Data 700 || return 1
    f284b_mkdir_descriptor "${F284B_OVERLAY_FD}" Data/SKSE 700 || return 1
    f284b_mkdir_descriptor "${F284B_OVERLAY_FD}" Data/SKSE/Plugins 700 || return 1
    f284b_copy_authenticated_fd "${dll}" "${F284B_OVERLAY_FD}" Data/SKSE/Plugins/GrassOracle.dll \
        "${dll_sha}" 1527296 755 700 user || return 1
    f284b_copy_authenticated_fd "${address}" "${F284B_OVERLAY_FD}" Data/SKSE/Plugins/versionlib-1-6-1170-0.bin \
        "${address_sha}" 795129 644 600 user || return 1
    [[ -n "${steam64}" && -n "${steam32}" && -n "${wine64}" && -n "${wineserver}" &&
        -n "${ntdll_unix}" && -n "${ntdll_windows}" ]] || return 1
    f284b_mkdir_descriptor "${runtime_fd}" steam-client 700 || return 1
    f284b_mkdir_descriptor "${runtime_fd}" steam-client/linux64 700 || return 1
    f284b_mkdir_descriptor "${runtime_fd}" steam-client/linux32 700 || return 1
    f284b_mkdir_descriptor "${runtime_fd}" steam-client/files 700 || return 1
    f284b_mkdir_descriptor "${runtime_fd}" steam-client/files/bin 700 || return 1
    f284b_mkdir_descriptor "${runtime_fd}" steam-client/files/lib 700 || return 1
    f284b_mkdir_descriptor "${runtime_fd}" steam-client/files/lib/wine 700 || return 1
    f284b_mkdir_descriptor "${runtime_fd}" steam-client/files/lib/wine/x86_64-unix 700 || return 1
    f284b_mkdir_descriptor "${runtime_fd}" steam-client/files/lib/wine/x86_64-windows 700 || return 1
    f284b_copy_authenticated_fd "${steam64}" "${runtime_fd}" steam-client/linux64/steamclient.so \
        "${steam64_sha}" 46520512 755 755 user || return 1
    f284b_copy_authenticated_fd "${steam32}" "${runtime_fd}" steam-client/linux32/steamclient.so \
        "${steam32_sha}" 48880896 755 755 user || return 1
    f284b_copy_authenticated_fd "${wine64}" "${runtime_fd}" steam-client/files/bin/wine64 \
        "${wine64_sha}" 16904 755 755 user || return 1
    f284b_copy_authenticated_fd "${wineserver}" "${runtime_fd}" steam-client/files/bin/wineserver \
        "${wineserver_sha}" 729712 755 755 user || return 1
    f284b_copy_authenticated_fd "${ntdll_unix}" "${runtime_fd}" steam-client/files/lib/wine/x86_64-unix/ntdll.so \
        "${ntdll_unix_sha}" 725048 555 555 user || return 1
    f284b_copy_authenticated_fd "${ntdll_windows}" "${runtime_fd}" steam-client/files/lib/wine/x86_64-windows/ntdll.dll \
        "${ntdll_windows_sha}" 1121318 555 555 user || return 1
    f284b_descriptor_identity "${runtime_fd}" "${runtime_identity}" || return 1
    f284b_descriptor_identity "${capture_fd}" "${capture_identity}" || return 1
    # Re-authenticate every staged launch artifact after copying and before
    # any host child is admitted. Verification walks from held root FDs.
    f284b_verify_staged_surface "${runtime_fd}" "${F284B_OVERLAY_FD}" || return 1

    # Hold executables before using descriptor-rooted /proc paths.
    local proton_fd gamescope_fd log_fd
    f284b_hold_authenticated_source "${proton}" "${proton_sha}" 755 88099 || return 1
    proton_fd="${F284B_HELD_SOURCE_FD}"
    f284b_register_held_source_as PROTON "${proton_fd}" 88099 "${proton_sha}" user || return 1
    f284b_hold_authenticated_source "${gamescope}" "${gamescope_sha}" 755 3396272 root || return 1
    gamescope_fd="${F284B_HELD_SOURCE_FD}"
    f284b_register_held_source_as GAMESCOPE "${gamescope_fd}" 3396272 "${gamescope_sha}" root || return 1
    observer_register_sensitive_fd "${proton_fd}" || return 1
    observer_register_sensitive_fd "${gamescope_fd}" || return 1
    f284b_mkdir_descriptor "${capture_fd}" proton-logs 700 || return 1
    set -o noclobber
    eval "exec {log_fd}>\"/proc/self/fd/${capture_fd}/gamescope.log\"" || {
        set +o noclobber
        return 1
    }
    set +o noclobber
    observer_register_sensitive_fd "${log_fd}" || return 1
    observer_register_sensitive_fd "${lock_fd}" || return 1
    # Functions are not external commands.  A clean env-i Bash child loads
    # the authenticated lifecycle library, closes every sensitive FD except
    # the exact descriptor set needed for descriptor-rooted execution, then
    # execs Gamescope/Proton. This is the same final boundary used by the
    # real branch; it is never reached while the readonly gate is zero.
    [[ -n "${XDG_RUNTIME_DIR:-}" && "${XDG_RUNTIME_DIR}" == /* &&
        "$(realpath -e -- "${XDG_RUNTIME_DIR}" 2>/dev/null || true)" == "${XDG_RUNTIME_DIR}" &&
        -d "${XDG_RUNTIME_DIR}" && ! -L "${XDG_RUNTIME_DIR}" &&
        "$(stat -Lc '%u:%a' "${XDG_RUNTIME_DIR}" 2>/dev/null || true)" == "$(id -u):700" ]] || return 1
    # These are the only host executables that cross the future child
    # boundary.  Revalidate their held descriptor metadata immediately before
    # constructing the env-i command; initial hold alone is not point-of-use
    # authentication.  Descriptor paths are immutable and cannot be replaced
    # between this check and exec by a mutable source pathname.
    f284b_validate_project_helper_use PROTON "/proc/self/fd/${proton_fd}" || return 1
    f284b_validate_project_helper_use GAMESCOPE "/proc/self/fd/${gamescope_fd}" || return 1
    env -i HOME="/proc/self/fd/${runtime_fd}/home" PATH=/usr/bin:/bin \
        XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR}" \
        GRASS_ORACLE_MODE=loaded-code-attestation-v8 \
        GRASS_ORACLE_LOADED_CODE_CONTRACT=ogc-loaded-code-attestation-staging-v1 \
        GRASS_ORACLE_LOADED_CODE_ARTIFACT_ID=ogc-loaded-code-attestation-probe-v1 \
        GRASS_ORACLE_LOADED_CODE_ARTIFACT_CONTRACT_SHA256=959ef846e388f9c4424778fa80856dc075540fb4ad6687dfdaaaa7cdf384bf1d \
        GRASS_ORACLE_LOADED_CODE_MANIFEST_SHA256=b2c3185b09cf6b39c3a18d8f45eec9b5eae5d12e7216eb5025e55f1b56da6833 \
        GRASS_ORACLE_LOADED_CODE_RUN_ID="${role}" GRASS_ORACLE_LOADED_CODE_REPETITION=1 \
        GRASS_ORACLE_RUNTIME=1.6.1170.0 \
        GRASS_ORACLE_LOADED_CODE_ADDRESS_LIBRARY_ID=13348 \
        GRASS_ORACLE_LOADED_CODE_ADDRESS_LIBRARY_SHA256=c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452 \
        GRASS_ORACLE_LOADED_CODE_ADDRESS_LIBRARY_SIZE=795129 \
        GRASS_ORACLE_LOADED_CODE_ADJACENT_ID=13349 \
        GRASS_ORACLE_TARGET_RVA=1705040 GRASS_ORACLE_LOADED_CODE_TARGET_RVA=1705040 \
        GRASS_ORACLE_LOADED_CODE_ADJACENT_RVA=1705408 \
        GRASS_ORACLE_TARGET_SIZE=349 GRASS_ORACLE_LOADED_CODE_TARGET_SIZE=349 \
        GRASS_ORACLE_EXPECTED_DISK_SHA256=5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e \
        GRASS_ORACLE_LOADED_CODE_EXPECTED_DISK_SHA256=5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e \
        GRASS_ORACLE_LOADED_CODE_IMAGE_SHA256=c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9 \
        GRASS_ORACLE_RUNTIME_ROOT="/proc/self/fd/${runtime_fd}" \
        GRASS_ORACLE_CAPTURE_ROOT="/proc/self/fd/${capture_fd}" \
        USER=steamuser LOGNAME=steamuser \
        GRASS_ORACLE_LOADED_CODE_ROLE="${role}" \
        STEAM_COMPAT_CLIENT_INSTALL_PATH="/proc/self/fd/${runtime_fd}/steam-client" \
        STEAM_COMPAT_APP_ID=489830 SteamAppId=489830 SteamGameId=489830 \
        PYTHONNOUSERSITE=1 LC_ALL=C LANG=C TERM=dumb \
        WINEPREFIX="/proc/self/fd/${runtime_fd}/compatdata/pfx" \
        STEAM_COMPAT_DATA_PATH="/proc/self/fd/${runtime_fd}/compatdata" \
        PROTON_LOG=1 PROTON_LOG_DIR="/proc/self/fd/${capture_fd}/proton-logs" \
        F284B_DESCRIPTOR_MODE=1 F284B_HELD_FDS="${F284B_HELD_FDS}" F284B_HELD_FD_META="${F284B_HELD_FD_META}" \
        F284B_CGROUP_SCOPE_FD="${F284B_CGROUP_SCOPE_FD:-}" F284B_CGROUP_SCOPE_IDENTITY="${F284B_CGROUP_SCOPE_IDENTITY:-}" \
        F284B_CGROUP_SCOPE_SIZE="${F284B_CGROUP_SCOPE_SIZE:-}" F284B_CGROUP_SCOPE_SHA256="${F284B_CGROUP_SCOPE_SHA256:-}" \
        F284B_CGROUP_SCOPE_PY_FD="${F284B_CGROUP_SCOPE_PY_FD:-}" F284B_CGROUP_SCOPE_PY_IDENTITY="${F284B_CGROUP_SCOPE_PY_IDENTITY:-}" \
        F284B_CGROUP_SCOPE_PY_SIZE="${F284B_CGROUP_SCOPE_PY_SIZE:-}" F284B_CGROUP_SCOPE_PY_SHA256="${F284B_CGROUP_SCOPE_PY_SHA256:-}" \
        F284B_OBSERVER_LIFECYCLE_FD="${F284B_OBSERVER_LIFECYCLE_FD:-}" F284B_OBSERVER_LIFECYCLE_IDENTITY="${F284B_OBSERVER_LIFECYCLE_IDENTITY:-}" \
        F284B_OBSERVER_LIFECYCLE_SIZE="${F284B_OBSERVER_LIFECYCLE_SIZE:-}" F284B_OBSERVER_LIFECYCLE_SHA256="${F284B_OBSERVER_LIFECYCLE_SHA256:-}" \
        F284B_PREFIX_SCANNER_FD="${F284B_PREFIX_SCANNER_FD:-}" F284B_PREFIX_SCANNER_IDENTITY="${F284B_PREFIX_SCANNER_IDENTITY:-}" \
        F284B_PREFIX_SCANNER_SIZE="${F284B_PREFIX_SCANNER_SIZE:-}" F284B_PREFIX_SCANNER_SHA256="${F284B_PREFIX_SCANNER_SHA256:-}" \
        F284B_PREFIX_SCAN_CAPTURE_FD="${F284B_PREFIX_SCAN_CAPTURE_FD:-}" F284B_PREFIX_SCAN_CAPTURE_IDENTITY="${F284B_PREFIX_SCAN_CAPTURE_IDENTITY:-}" \
        F284B_PREFIX_SCAN_CAPTURE_SIZE="${F284B_PREFIX_SCAN_CAPTURE_SIZE:-}" F284B_PREFIX_SCAN_CAPTURE_SHA256="${F284B_PREFIX_SCAN_CAPTURE_SHA256:-}" \
        OBSERVER_CGROUP_SCOPE_PY="/proc/self/fd/${F284B_CGROUP_SCOPE_PY_FD}" \
        OBSERVER_PREFIX_SCAN_TOOL="/proc/self/fd/${F284B_PREFIX_SCANNER_FD}" \
        OBSERVER_PREFIX_SCAN_CAPTURE_TOOL="/proc/self/fd/${F284B_PREFIX_SCAN_CAPTURE_FD}" \
        OBSERVER_SENSITIVE_FDS="${OBSERVER_SENSITIVE_FDS} ${F284B_HELD_FDS}" \
        /usr/bin/bash --noprofile --norc -p -c 'source "$1"; OBSERVER_SENSITIVE_FDS="$6"; export OBSERVER_SENSITIVE_FDS; cd "/proc/self/fd/$2" || exit 125; observer_exec_without_sensitive_fds_except_many "$3" "/proc/self/fd/$4" --backend headless -- "/proc/self/fd/$5" run "/proc/self/fd/$2/skse64_loader.exe"' \
        f284b-child "/proc/self/fd/${F284B_OBSERVER_LIFECYCLE_FD}" "${F284B_OVERLAY_FD}" \
        "${capture_fd} ${runtime_fd} ${F284B_OVERLAY_FD} ${gamescope_fd} ${proton_fd}" \
        "${gamescope_fd}" "${proton_fd}" \
        "${OBSERVER_SENSITIVE_FDS} ${F284B_HELD_FDS}" \
        >&"${log_fd}" 2>&1 &
    launch_pid="$!"
    launch_starttime="$(observer_process_starttime "${launch_pid}" || true)"
    launcher_pid="${launch_pid}"; launcher_starttime="${launch_starttime}"
    observer_wait_process_exit_bounded "${launch_pid}" 300 || true
    if [[ "${OBSERVER_WAIT_REAPED:-0}" != 1 &&
        "${launch_starttime}" =~ ^[0-9]+$ ]] && observer_child_reaped_or_gone "${launch_pid}"; then
        observer_reap_child_if_safe "${launch_pid}" "${launch_starttime}" || true
    fi
    if [[ "${OBSERVER_WAIT_REAPED:-0}" == 1 ]]; then
        child_exit="${OBSERVER_WAIT_STATUS:-null}"; child_status=complete
        launcher_pid=""; launcher_starttime=""
    fi
    # A child cannot turn a staged replacement into a successful packet. Do a
    # complete descriptor-relative attestation again before cleanup/evidence;
    # any mutation is a measured post-child failure.
    if ! f284b_verify_staged_surface "${runtime_fd}" "${F284B_OVERLAY_FD}" ||
        ! f284b_validate_project_helper_use PROTON "/proc/self/fd/${proton_fd}" ||
        ! f284b_validate_project_helper_use GAMESCOPE "/proc/self/fd/${gamescope_fd}"; then
        child_status=failed
        runner_failure=staged-surface-mutated
    fi
    F284B_CHILD_STATUS="${child_status}" F284B_CHILD_EXIT="${child_exit}"
    export F284B_CHILD_STATUS F284B_CHILD_EXIT
    [[ "${child_status}" == complete ]] && cleanup_abnormal=0
    f284b_cleanup_owned_processes "${cleanup_abnormal}" || child_status=failed
    [[ "${F284B_CLEANUP_STATUS}" == clean && "${F284B_SURVIVOR_COUNT}" == 0 ]] || child_status=failed
    F284B_CHILD_STATUS="${child_status}"
    export F284B_CHILD_STATUS
    if [[ "${F284B_CLEANUP_STATUS}" != clean ]]; then
        if [[ "${F284B_SURVIVOR_COUNT}" != 0 ]]; then
            runner_failure=survivors-present
        else
            runner_failure=cleanup-failed
        fi
    elif [[ "${child_status}" != complete ]]; then
        runner_failure=child-exit-before-native-terminal
    fi
    # Cleanup/retention evidence is now fixed. Do not leave the EXIT trap
    # installed while native terminal publication runs; a second cleanup would
    # be a reentrant lifecycle mutation.
    trap - EXIT INT TERM
    local raw_log="/proc/self/fd/${capture_fd}/GrassOracle.raw.log"
    F284B_FAILURE_REASON=native-log-missing
    export F284B_FAILURE_REASON
    if ! f284b_collect_bounded_log \
        "/proc/self/fd/${runtime_fd}/compatdata/pfx/drive_c/users/steamuser/Documents/My Games/Skyrim.INI/SKSE/GrassOracle.log" \
        "${capture_fd}" GrassOracle.raw.log; then
        F284B_FAILURE_PUBLISHED=1
        f284b_publish_failure_after_cleanup >/dev/null 2>&1 || true
        return 1
    fi
    [[ -f "${raw_log}" && ! -L "${raw_log}" ]] || {
        F284B_FAILURE_PUBLISHED=1
        f284b_publish_failure_after_cleanup >/dev/null 2>&1 || true
        return 1
    }
    F284B_FAILURE_REASON=native-log-invalid
    export F284B_FAILURE_REASON
    f284b_validate_project_helper_use NORMALIZER "${normalizer}" || return 1
    if ! terminal_payload="$(f284b_run_python_helper NORMALIZER --path "${normalizer}" --terminal --input "${raw_log}" --validate-only)"; then
        F284B_FAILURE_PUBLISHED=1
        f284b_publish_failure_after_cleanup >/dev/null 2>&1 || true
        return 1
    fi
    if ! terminal_status="$(printf '%s\n' "${terminal_payload}" | /usr/bin/python3 -I -c \
        'import json,sys; status=json.load(sys.stdin).get("status"); raise SystemExit(1) if status not in {"complete", "refused"} else print(status)'
    )"; then
        F284B_FAILURE_PUBLISHED=1
        f284b_publish_failure_after_cleanup >/dev/null 2>&1 || true
        return 1
    fi
    F284B_FAILURE_REASON=publication-failed
    export F284B_FAILURE_REASON
    f284b_validate_project_helper_use NORMALIZER "${normalizer}" || return 1
    if ! printf '%s\n' "${terminal_payload}" | f284b_run_python_helper NORMALIZER --path "${normalizer}" --terminal --publish-validated \
        --input "${raw_log}" --output "/proc/self/fd/${capture_fd}/LoadedCodeTerminal.json" \
        --directory-fd "${capture_fd}"; then
        F284B_FAILURE_PUBLISHED=1
        f284b_publish_failure_after_cleanup >/dev/null 2>&1 || true
        return 1
    fi
    f284b_validate_project_helper_use NORMALIZER "${normalizer}" || return 1
    if ! printf '%s\n' "${terminal_payload}" | f284b_run_python_helper NORMALIZER --path "${normalizer}" --envelope --publish-validated \
        --input "${raw_log}" --output "/proc/self/fd/${capture_fd}/LoadedCodeEnvelope.json" \
        --directory-fd "${capture_fd}" --authenticated-plugin-sha256 "${dll_sha}"; then
        F284B_FAILURE_PUBLISHED=1
        f284b_publish_failure_after_cleanup >/dev/null 2>&1 || true
        return 1
    fi
    F284B_FAILURE_REASON=publication-failed
    export F284B_FAILURE_REASON
    if ! f284b_publish_runner_and_lifecycle "${capture_fd}" \
        "${capture_identity}" "${outcome_writer}" "${lifecycle_writer}" \
        "${child_status}" "${child_exit}" "${F284B_CLEANUP_STATUS}" \
        "${F284B_SURVIVOR_COUNT}" "${runner_failure}" "${terminal_status}"; then
        F284B_FAILURE_PUBLISHED=1
        f284b_publish_failure_after_cleanup >/dev/null 2>&1 || true
        return 1
    fi
    F284B_FAILURE_REASON=none
    export F284B_FAILURE_REASON
    return 0
}

f284b_sealed_python()
{
    # Closed Phase-2 role map.  The native bootstrap authenticates every
    # descriptor and mounts these exact labels before this function is parsed;
    # this function never derives a source from the public project root.
    local label="${1:-}" path
    shift || return 1
    case "${label}" in
        PACKET) path=/sealed/project-manifest-packet ;;
        DESCRIPTOR_IO) path=/sealed/project-descriptor-io ;;
        ROOT_HELPER) path=/sealed/project-root-helper ;;
        FAKE_CHILD) path=/sealed/project-fake-child ;;
        RUNNER) path=/sealed/project-runner ;;
        NORMALIZER) path=/sealed/project-normalizer ;;
        CAPTURE) path=/sealed/project-prefix-scan-capture ;;
        OUTCOME_WRITER) path=/sealed/project-runner-outcome-writer ;;
        LIFECYCLE_WRITER) path=/sealed/project-lifecycle-writer ;;
        *) return 1 ;;
    esac
    [[ -f "${path}" && ! -L "${path}" ]] || return 1
    /usr/bin/python3 -I "${path}" "$@"
}

f284b_fixture_lifecycle_sealed()
{
    # Process-free Phase-2 fixture mode.  All project roles below are fixed
    # sealed mounts.  The only writable paths are private namespace tmpfs
    # directories; no argument or environment value selects a project source.
    local trace="" packet_output runner_output capture_output
    local runtime_fd data_fd capture_fd prefix_root_fd prefix_data_fd prefix_fd
    local runtime_identity runtime_device runtime_inode prefix_root_identity
    local prefix_root_device prefix_root_inode prefix_pid
    local fixture_root=/runtime/f284b-sealed-lifecycle
    local normalizer_input=/runtime/f284b-sealed-lifecycle/native.log
    local normalizer_output
    [[ "${F284B_SEALED_LIFECYCLE_MODE:-0}" == 1 &&
        "${F284B_SEALED_COMPONENT_ROOT:-}" == /sealed &&
        "${F284B_MANIFEST_PATH:-}" == /sealed/manifest ]] || return 41
    for path in /sealed/manifest /sealed/project-f284b-lifecycle \
        /sealed/project-cgroup-scope-shell /sealed/project-lifecycle \
        /sealed/project-land-private-root; do
        [[ -f "${path}" && ! -L "${path}" ]] || return 41
    done
    printf '%s\n' 'f284b-joined-sealed-lifecycle-started'
    # These are executable/source roles, not copies of their public siblings:
    # Bash parses the authenticated observer bytes directly from /sealed.
    source /sealed/project-cgroup-scope-shell || return 41
    source /sealed/project-lifecycle || return 41
    source /sealed/project-land-private-root || return 41
    trace="${trace}sourced-observer-shells,"
    OBSERVER_SCOPE_INNER=1
    OBSERVER_SCOPE_UNIT=ogc-large-ref-merge-20260831T000000Z-1-1.service
    OBSERVER_CGROUP_SCOPE_PY=/sealed/project-cgroup-scope-python
    export OBSERVER_SCOPE_INNER OBSERVER_SCOPE_UNIT OBSERVER_CGROUP_SCOPE_PY
    observer_scope_bootstrap /sealed/project-f284b-lifecycle || return 41
    trace="${trace}cgroup-scope-source,"

    # The packet and runner are executed from sealed mounts.  The packet's
    # sealed mode authenticates its fixed /sealed/<label> component map and
    # its separately mounted manifest, with no public-tree fallback.
    packet_output="$(f284b_sealed_python PACKET --preflight)" || return 41
    [[ "${packet_output}" == *'"manifest_component_count":20'* &&
        "${packet_output}" == *'"runtime_launched":false'* ]] || return 41
    trace="${trace}packet-executed,"
    runner_output="$(f284b_sealed_python RUNNER --preflight)" || return 41
    [[ "${runner_output}" == *'"runtime_launched":false'* ]] || return 41
    trace="${trace}runner-executed,"

    /usr/bin/chmod 700 /runtime || return 41
    exec {runtime_fd}< /runtime || return 41
    runtime_identity="$(/usr/bin/stat -Lc '%d:%i' "/proc/self/fd/${runtime_fd}")" || return 41
    runtime_device="${runtime_identity%%:*}"
    runtime_inode="${runtime_identity#*:}"
    [[ "${runtime_device}" =~ ^[0-9]+$ && "${runtime_inode}" =~ ^[1-9][0-9]*$ ]] || return 41
    f284b_sealed_python DESCRIPTOR_IO mkdir --destination-fd "${runtime_fd}" \
        --name f284b-sealed-lifecycle --mode 700 || return 41
    exec {capture_fd}<"${fixture_root}" || return 41
    f284b_sealed_python DESCRIPTOR_IO mkdir --destination-fd "${runtime_fd}" \
        --name data --mode 700 || return 41
    exec {data_fd}<"/runtime/data" || return 41
    # The joined proof's synthetic prefix is the actual private /prefix tmpfs
    # mounted by bwrap, not the lifecycle's capture/runtime directory. Build
    # it through the sealed descriptor broker, record an identity marker via
    # the held directory FD, and later prove the sealed scanner observes and
    # then loses its short-lived owned process.
    /usr/bin/chmod 700 /prefix || return 41
    exec {prefix_root_fd}< /prefix || return 41
    prefix_root_identity="$(/usr/bin/stat -Lc '%d:%i' \
        "/proc/self/fd/${prefix_root_fd}")" || return 41
    prefix_root_device="${prefix_root_identity%%:*}"
    prefix_root_inode="${prefix_root_identity#*:}"
    [[ "${prefix_root_device}" =~ ^[0-9]+$ &&
        "${prefix_root_inode}" =~ ^[1-9][0-9]*$ ]] || return 41
    f284b_sealed_python DESCRIPTOR_IO mkdir --destination-fd "${prefix_root_fd}" \
        --name data --mode 700 || return 41
    exec {prefix_data_fd}< /prefix/data || return 41
    f284b_sealed_python DESCRIPTOR_IO mkdir --destination-fd "${prefix_data_fd}" \
        --name prefix --mode 700 || return 41
    exec {prefix_fd}< /prefix/data/prefix || return 41
    printf '%s\n' 'f284b-synthetic-prefix-v1' > \
        "/proc/self/fd/${prefix_fd}/.f284b-prefix-marker" || return 41
    /usr/bin/chmod 600 "/proc/self/fd/${prefix_fd}/.f284b-prefix-marker" || return 41
    trace="${trace}descriptor-io-executed,"

    # Root creation is fixture-safe because /runtime is a private tmpfs.  It
    # demonstrates the authenticated helper contract without a host root or
    # a runtime/prefix path.
    f284b_sealed_python ROOT_HELPER --parent-fd "${runtime_fd}" \
        --parent-device "${runtime_device}" --parent-inode "${runtime_inode}" \
        --leaf f284b-root-helper --create >/dev/null || return 41
    trace="${trace}root-helper-executed,"

    # The fake child is intentionally retained as fake evidence and cannot
    # claim a native terminal.  Its source is nevertheless executed from the
    # sealed component map.
    f284b_sealed_python FAKE_CHILD --capture-root "${fixture_root}" \
        --mode refused || return 41
    trace="${trace}fake-child-executed,"

    # Exercise the normalizer and its sealed contract/spec dependency on a
    # deterministic refusal terminal; this is not production loaded-byte
    # evidence and is never published under native names.
    umask 077
    printf '%s\n' \
        '[2026-08-31 00:00:00.000] [info] Loaded-code attestation v8 active: runtime=1.6.1170.0 contract=ogc-loaded-code-attestation-staging-v1 artifact=ogc-loaded-code-attestation-probe-v1 size=349 role=loaded-code-01' \
        '[2026-08-31 00:00:00.001] [info] Loaded-code attestation v8 admitted: role=loaded-code-01 repetition=1' \
        '{"artifact_contract_sha256":"959ef846e388f9c4424778fa80856dc075540fb4ad6687dfdaaaa7cdf384bf1d","artifact_id":"ogc-loaded-code-attestation-probe-v1","contract":"ogc-loaded-code-attestation-staging-v1","event":"loaded-code-attestation-terminal-v8","expected_disk_sha256":"5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e","failure":"contract-refused","mode":"loaded-code-attestation-v8","native_execution":true,"observation_count":0,"observed_loaded_sha256":null,"region_class":"refused","repetition":1,"result":"refused","role":"loaded-code-01","run_id":"loaded-code-01","schema":8,"status":"refused","target_rva":1705040,"target_size":349,"runtime_target":"1.6.1170.0"}' \
        >"${normalizer_input}" || return 41
    /usr/bin/chmod 600 "${normalizer_input}" || return 41
    normalizer_output="$(F284B_SEALED_CONTRACT_PATH=/sealed/project-contract \
        F284B_SEALED_SPEC_PATH=/sealed/project-contract-spec \
        f284b_sealed_python NORMALIZER --terminal --validate-only \
        --input "${normalizer_input}")" || return 41
    [[ "${normalizer_output}" == *'"status":"refused"'* ]] || return 41
    trace="${trace}normalizer-executed,"

    f284b_sealed_python OUTCOME_WRITER --output "${fixture_root}/runner.json" \
        --role loaded-code-01 --child-status complete --child-exit-status 0 \
        --failure setup-refused --cleanup-status clean --survivor-count 0 \
        --terminal-status refused || return 41
    f284b_sealed_python LIFECYCLE_WRITER --output "${fixture_root}/lifecycle.json" \
        --role loaded-code-01 --child-status complete --child-exit-status 0 \
        --cleanup-status clean --survivor-count 0 --retention-status retained-verified \
        --terminal-status refused || return 41
    trace="${trace}writers-executed,"

    # Capture invokes the sealed prefix scanner against this namespace's own
    # /proc. The synthetic process carries the exact ownership variables and
    # runs from /prefix/data/prefix, so this is real scanner evidence for the
    # private tmpfs prefix rather than a hash-only fixture. Readiness and
    # release are explicit FIFOs inside private /runtime: the scanner cannot
    # run until the child has established cwd/environment and signalled ready,
    # and the zero-survivor scan cannot run until the parent has released and
    # reaped that child. Every wait is bounded and failure kills/reaps the
    # exact child before removing the handshake FIFOs.
    local prefix_mode="${F284B_JOINED_PREFIX_MODE:-normal}"
    case "${prefix_mode}" in
        normal|completion|timeout|child-before-ready|stall-before-release|no-done|scanner-failure) ;;
        *) return 41 ;;
    esac
    local ready_fifo=/runtime/f284b-prefix-ready release_fifo=/runtime/f284b-prefix-release
    local done_fifo=/runtime/f284b-prefix-done
    local ready_fd="" release_fd="" done_fd=""
    # Every endpoint is opened read/write by the parent before the child is
    # created. This prevents FIFO open itself from defeating the read/write
    # deadlines. The child receives only these three explicitly passed FDs;
    # sealed Python helpers close them through their inherited-FD census.
    f284b_joined_prefix_cleanup() {
        local cleanup_pid="${1:-}" terminate="${2:-1}" require_zero="${3:-0}"
        local cleanup_status=0 killed=0 deadline=$((SECONDS + 5))
        local proc_stat="" proc_state=""
        if [[ "${cleanup_pid}" =~ ^[1-9][0-9]*$ ]]; then
            if [[ "${terminate}" == 1 ]]; then
                kill "${cleanup_pid}" 2>/dev/null || true
            fi
            while :; do
                proc_stat="$(/usr/bin/cat "/proc/${cleanup_pid}/stat" 2>/dev/null || true)"
                if [[ -z "${proc_stat}" ]]; then
                    break
                fi
                proc_state="${proc_stat##*) }"
                proc_state="${proc_state:0:1}"
                [[ "${proc_state}" == Z ]] && break
                if (( SECONDS >= deadline )); then
                    if [[ "${killed}" == 0 ]]; then
                        kill -KILL "${cleanup_pid}" 2>/dev/null || true
                        killed=1
                        deadline=$((SECONDS + 2))
                    else
                        cleanup_status=1
                        break
                    fi
                fi
            done
            if [[ -z "${proc_stat}" || "${proc_state}" == Z ]]; then
                if ! wait "${cleanup_pid}" 2>/dev/null && [[ "${require_zero}" == 1 ]]; then
                    cleanup_status=1
                fi
            else
                cleanup_status=1
            fi
        fi
        prefix_pid=""
        if [[ "${ready_fd}" =~ ^[0-9]+$ ]]; then
            exec {ready_fd}>&- || cleanup_status=1
            ready_fd=""
        fi
        if [[ "${release_fd}" =~ ^[0-9]+$ ]]; then
            exec {release_fd}>&- || cleanup_status=1
            release_fd=""
        fi
        if [[ "${done_fd}" =~ ^[0-9]+$ ]]; then
            exec {done_fd}>&- || cleanup_status=1
            done_fd=""
        fi
        local fifo
        for fifo in "${ready_fifo}" "${release_fifo}" "${done_fifo}"; do
            /usr/bin/unlink -- "${fifo}" 2>/dev/null || true
            [[ ! -e "${fifo}" ]] || cleanup_status=1
        done
        return "${cleanup_status}"
    }
    f284b_joined_prefix_abort() {
        local refusal_token="$1" cleanup_pid="${2:-${prefix_pid:-}}"
        if ! f284b_joined_prefix_cleanup "${cleanup_pid}" 1 0; then
            printf '%s\n' 'f284b-joined-prefix-cleanup-refused'
        else
            printf '%s\n' "${refusal_token}"
        fi
        return 41
    }
    if ! /usr/bin/mkfifo -m 600 "${ready_fifo}"; then
        f284b_joined_prefix_abort 'f284b-joined-prefix-setup-refused' || return 41
    fi
    if ! exec {ready_fd}<>"${ready_fifo}"; then
        f284b_joined_prefix_abort 'f284b-joined-prefix-setup-refused' || return 41
    fi
    /usr/bin/mkfifo -m 600 "${release_fifo}" || {
        f284b_joined_prefix_abort 'f284b-joined-prefix-setup-refused' || return 41
    }
    if ! exec {release_fd}<>"${release_fifo}"; then
        f284b_joined_prefix_abort 'f284b-joined-prefix-setup-refused' || return 41
    fi
    /usr/bin/mkfifo -m 600 "${done_fifo}" || {
        f284b_joined_prefix_abort 'f284b-joined-prefix-setup-refused' || return 41
    }
    if ! exec {done_fd}<>"${done_fifo}"; then
        f284b_joined_prefix_abort 'f284b-joined-prefix-setup-refused' || return 41
    fi
    WINEPREFIX=/prefix/data/prefix STEAM_COMPAT_DATA_PATH=/prefix/data \
        /usr/bin/python3 -I -c \
        'import os, signal, sys; mode = sys.argv[1]; ready_fd = int(sys.argv[2]); release_fd = int(sys.argv[3]); done_fd = int(sys.argv[4]); keep = {0, 1, 2, ready_fd, release_fd, done_fd}; exec("def close(fd):\n try: os.close(fd)\n except OSError: pass"); [close(int(entry)) for entry in os.listdir("/proc/self/fd") if entry.isdigit() and int(entry) not in keep]; os.chdir("/prefix/data/prefix"); (os.write(ready_fd, b"refused\n"), os._exit(42)) if mode == "child-before-ready" else None; os.write(ready_fd, b"ready\n"); signal.pause() if mode == "stall-before-release" else None; token = os.read(release_fd, 64); signal.pause() if mode == "no-done" else None; os.write(done_fd, b"done\n" if token == b"release\n" else b"fail\n"); raise SystemExit(0 if token == b"release\n" else 1)' \
        "${prefix_mode}" "${ready_fd}" "${release_fd}" "${done_fd}" 2>/dev/null &
    prefix_pid=$!
    local prefix_ready=""
    if ! IFS= read -r -t 5 prefix_ready <&"${ready_fd}" ||
        [[ "${prefix_ready}" != ready ]]; then
        f284b_joined_prefix_abort 'f284b-joined-prefix-ready-refused' "${prefix_pid}" || return 41
    fi
    local scanner_size=38602
    local scanner_sha=c12058f5b9c9ef145e36854d88188b8ee586dd8da3490b9bdc026ab65eaeb590
    local scanner_path=/sealed/project-prefix-scanner
    if [[ "${prefix_mode}" == scanner-failure ]]; then
        scanner_path=/sealed/project-prefix-scanner-missing
    fi
    capture_output="$(F284B_DESCRIPTOR_MODE=1 F284B_SEALED_COMPONENT_MODE=1 \
        F284B_PREFIX_SCANNER_SIZE="${scanner_size}" \
        F284B_PREFIX_SCANNER_SHA256="${scanner_sha}" \
        f284b_sealed_python CAPTURE --runtime-fd "${runtime_fd}" \
        --runtime-device "${runtime_device}" --runtime-inode "${runtime_inode}" \
        --limit 65536 --scanner "${scanner_path}" --proc-root /proc \
        --uid "$(/usr/bin/id -u)" --runtime-root /prefix \
        --data-path /prefix/data --prefix-path /prefix/data/prefix)" || {
        f284b_joined_prefix_abort 'f284b-joined-prefix-capture-refused' "${prefix_pid}" || return 41
    }
    if [[ "${capture_output}" != status=0* ||
        "${capture_output}" != *'payload=\x'* ]]; then
        f284b_joined_prefix_abort 'f284b-joined-prefix-observed-refused' "${prefix_pid}" || return 41
    fi
    if ! printf '%s\n' release >&"${release_fd}"; then
        f284b_joined_prefix_abort 'f284b-joined-prefix-release-refused' "${prefix_pid}" || return 41
    fi
    local prefix_done=""
    if ! IFS= read -r -t 5 prefix_done <&"${done_fd}" ||
        [[ "${prefix_done}" != done ]]; then
        if [[ "${prefix_mode}" == stall-before-release ]]; then
            f284b_joined_prefix_abort 'f284b-joined-prefix-release-refused' "${prefix_pid}" || return 41
        else
            f284b_joined_prefix_abort 'f284b-joined-prefix-done-refused' "${prefix_pid}" || return 41
        fi
    fi
    if ! f284b_joined_prefix_cleanup "${prefix_pid}" 0 1; then
        printf 'f284b-joined-prefix-reap-refused\n'
        return 41
    fi
    capture_output="$(F284B_DESCRIPTOR_MODE=1 F284B_SEALED_COMPONENT_MODE=1 \
        F284B_PREFIX_SCANNER_SIZE="${scanner_size}" \
        F284B_PREFIX_SCANNER_SHA256="${scanner_sha}" \
        f284b_sealed_python CAPTURE --runtime-fd "${runtime_fd}" \
        --runtime-device "${runtime_device}" --runtime-inode "${runtime_inode}" \
        --limit 65536 --scanner "${scanner_path}" --proc-root /proc \
        --uid "$(/usr/bin/id -u)" --runtime-root /prefix \
        --data-path /prefix/data --prefix-path /prefix/data/prefix)" || {
        printf 'f284b-joined-prefix-zero-survivors-refused\n'
        return 41
    }
    [[ "${capture_output}" == 'status=0 overflow=0 size=0 payload=' &&
        -f "/proc/self/fd/${prefix_fd}/.f284b-prefix-marker" ]] || return 41
    trace="${trace}scanner-capture-executed,prefix-observed,prefix-zero-survivors,"
    printf '%s\n' 'f284b-joined-prefix-observed' 'f284b-joined-prefix-zero-survivors'

    case "${F284B_JOINED_DESCENDANT_MODE:-normal}" in
        normal) ;;
        completion)
            (
                cd /prefix/data/prefix || exit 1
                exec /usr/bin/sleep 0.2
            ) &
            local joined_descendant_pid=$!
            wait "${joined_descendant_pid}" || return 41
            printf '%s\n' 'f284b-joined-descendant=completed'
            trace="${trace}joined-descendant-completed,"
            ;;
        timeout)
            (
                cd /prefix/data/prefix || exit 1
                exec /usr/bin/sleep 120
            ) &
            local joined_descendant_pid=$!
            # The child inherits this service's output pipe. The bounded
            # parent must kill/collect the exact unit before it can report
            # timeout, proving no output holder survives namespace teardown.
            printf '%s\n' 'f284b-joined-descendant=holds-output'
            wait "${joined_descendant_pid}"
            ;;
        *) return 41 ;;
    esac

    exec {prefix_fd}<&- || return 41
    exec {prefix_data_fd}<&- || return 41
    exec {prefix_root_fd}<&- || return 41
    exec {data_fd}<&- || return 41
    exec {capture_fd}<&- || return 41
    exec {runtime_fd}<&- || return 41
    printf '%s\n' '{"schema":2842,"mode":"sealed-lifecycle","contract":"ogc-f284b-sealed-lifecycle-v1","runtime_launched":false,"executed":"packet,runner,descriptor-io,root-helper,fake-child,normalizer,writers,scanner-capture","sourced":"cgroup-scope-shell,process-lifecycle-shell,land-private-root-shell","validated_only":"cgroup-scope-python,project-native-probe,validator,shell-runner","refused":"shell-runner-public-actions","trace":"'"${trace%,}"'"}'
    return 0
}

# F-284C real-parent proof.  Unlike the intermediate namespace-only layout
# proof below, this branch uses the actual ignored private parents supplied
# as descriptor-backed mounts, the descriptor broker lock, the production
# root helper, and the production scanner/cleanup state machine.  It stops
# before the Gamescope/Proton/Wine boundary.
f284b_f284c_hold_sealed_helpers()
{
    local spec label path mode size digest fd identity
    F284B_DESCRIPTOR_MODE=1 F284B_HELD_FDS="" F284B_HELD_FD_META=""
    export F284B_DESCRIPTOR_MODE F284B_HELD_FDS F284B_HELD_FD_META
    local -a specs=(
        "ROOT_HELPER|project-root-helper|755|3417|d388ad455f9d4cbcb482211d4696d005e0e616426b7a1f5b616d5662ae1bb53f"
        "OUTCOME_WRITER|project-runner-outcome-writer|755|3923|ddda09975eb43c23d34b8bddfbb4e220e3c6297c27bab39fb975f52daab9482a"
        "LIFECYCLE_WRITER|project-lifecycle-writer|755|3485|5aec4e05c259772e3ac276127e1e9f178a43a4f396cd686e5aabe0854221813e"
        "NORMALIZER|project-normalizer|755|12222|75f46a66fff1a57d351a06673b5d1cbf41c554b32626ee41f99b052ab8222654"
        "CGROUP_SCOPE|project-cgroup-scope-shell|644|12957|4527a18244803ec9d642b7cf0c49bdb0c043f77f545bf9bbee612a6331d4b75f"
        "CGROUP_SCOPE_PY|project-cgroup-scope-python|644|6082|b8a1cf9bd2ddcc385ee554abac2944c4ff7a9f28451baf46f28379a39b723175"
        "OBSERVER_LIFECYCLE|project-lifecycle|644|71230|a9ece057055c470d4bcd9443442a7b36de30b2d3b57d1b0ec8b549aaba626fad"
        "PREFIX_SCANNER|project-prefix-scanner|644|38602|c12058f5b9c9ef145e36854d88188b8ee586dd8da3490b9bdc026ab65eaeb590"
        "PREFIX_SCAN_CAPTURE|project-prefix-scan-capture|644|20951|b4767e041566fbfbb1b4e3660747279def5520a32c92d24bb54183d8a4590409"
        "LAND_PRIVATE_ROOT|project-land-private-root|644|1407|596c1641729369c3ef85f69ee977e4a32c473661bc17ec18dd76b16db24b1e6f"
        "DESCRIPTOR_IO|project-descriptor-io|644|27187|080a1978d189fa93461291609e5de007a388d356a14de617612fd7fd36fea401"
    )
    for spec in "${specs[@]}"; do
        IFS='|' read -r label path mode size digest <<<"${spec}"
        f284b_hold_authenticated_source "/sealed/${path}" "${digest}" "${mode}" "${size}" user || return 1
        fd="${F284B_HELD_SOURCE_FD}"
        f284b_register_held_source_as "${label}" "${fd}" "${size}" "${digest}" user || return 1
    done
    F284B_DESCRIPTOR_IO_PATH="/proc/self/fd/${F284B_DESCRIPTOR_IO_FD}"
    export F284B_DESCRIPTOR_IO_PATH
    return 0
}

f284b_f284c_real_parent_sealed()
{
    [[ "${F284B_F284C_REAL_PARENT:-0}" == 1 &&
        "${F284B_F284C_STAGING_MODE:-0}" == 1 ]] || return 41
    f284b_f284c_hold_sealed_helpers || return 41
    f284b_source_reviewed_observers /sealed || return 41
    # This is the actual transient service cgroup, not a synthetic cgroup
    # callback.  Its existence is required before any private root is made.
    local cgroup_line
    cgroup_line="$(/usr/bin/awk -F: 'NF == 3 && $1 == "0" {print $3; exit}' /proc/self/cgroup)"
    [[ "${cgroup_line}" == /* && "${cgroup_line}" != *..* ]] || return 41
    printf '%s\n' 'f284c-real-parent-cgroup=observed'
    local runtime_parent_fd capture_parent_fd runtime_identity capture_identity
    exec {runtime_parent_fd}< /host-runtime-parent || return 41
    exec {capture_parent_fd}< /host-capture-parent || return 41
    runtime_identity="$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/${runtime_parent_fd}")" || return 41
    capture_identity="$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/${capture_parent_fd}")" || return 41
    [[ "${runtime_identity}" =~ ^[0-9]+:[0-9]+:$(id -u):700$ &&
        "${capture_identity}" =~ ^[0-9]+:[0-9]+:$(id -u):700$ ]] || return 41
    export F284B_RUNTIME_PARENT_FD="${runtime_parent_fd}"
    export F284B_RUNTIME_PARENT_DEVICE="${runtime_identity%%:*}"
    export F284B_RUNTIME_PARENT_INODE="${runtime_identity#*:}"; F284B_RUNTIME_PARENT_INODE="${F284B_RUNTIME_PARENT_INODE%%:*}"
    export F284B_CAPTURE_PARENT_FD="${capture_parent_fd}"
    export F284B_CAPTURE_PARENT_DEVICE="${capture_identity%%:*}"
    export F284B_CAPTURE_PARENT_INODE="${capture_identity#*:}"; F284B_CAPTURE_PARENT_INODE="${F284B_CAPTURE_PARENT_INODE%%:*}"
    export F284B_PARENT_FD="${runtime_parent_fd}"
    # The manager OpenFile descriptors are read-only descriptors, while the
    # bwrap bind-fd mount itself must remain writable for the exact lock/root
    # creation boundary.  Probe that mount via the same descriptor-open path
    # used by the broker and remove the fixed probe before continuing.
    local parent_probe="/proc/self/fd/${runtime_parent_fd}/.ogc-f284c-parent-probe"
    if ! /usr/bin/touch -- "${parent_probe}"; then
        printf '%s\n' 'f284c-parent-touch-refused'
        return 41
    fi
    /usr/bin/rm -- "${parent_probe}" || return 41
    local io_path="/proc/self/fd/${F284B_DESCRIPTOR_IO_FD}"
    if ! f284b_validate_project_helper_use DESCRIPTOR_IO "${io_path}"; then
        printf '%s\n' 'f284c-descriptor-io-refused'
        return 41
    fi
    # The broker creates/flocks the real private-parent lock and transfers it
    # to the sealed continuation.  The lifecycle source is still the held
    # descriptor-mounted snapshot, never a public sibling path.
    if f284b_run_python_helper DESCRIPTOR_IO --path "${io_path}" lock-exec \
        --parent-fd "${runtime_parent_fd}" --parent-device "${F284B_RUNTIME_PARENT_DEVICE}" \
        --parent-inode "${F284B_RUNTIME_PARENT_INODE}" --capture-parent /host-capture-parent \
        --capture-device "${F284B_CAPTURE_PARENT_DEVICE}" --capture-inode "${F284B_CAPTURE_PARENT_INODE}" \
        --leaf .land-v2-native.lock -- /usr/bin/python3 -I "${io_path}" hold-exec \
        --path /sealed/project-f284b-lifecycle --sha256 "${F284B_LIFECYCLE_SHA256}" \
        --size "${F284B_LIFECYCLE_SIZE}" --mode 644 --uid "$(id -u)" --real-gate -- --f284c-real-parent-inner; then
        :
    else
        printf '%s\n' 'f284c-lock-exec-refused'
        return 41
    fi
}

f284b_f284c_real_parent_locked()
{
    [[ "${F284B_LOCK_HELD:-0}" == 1 && "${F284B_REAL_LAUNCH_GATE:-0}" == 1 ]] || {
        printf '%s\n' 'f284c-inner-gate-refused'; return 41;
    }
    f284b_close_continuation_source || { printf '%s\n' 'f284c-inner-source-refused'; return 41; }
    F284B_DESCRIPTOR_IO_PATH="/proc/self/fd/${F284B_DESCRIPTOR_IO_FD:-}"
    export F284B_DESCRIPTOR_IO_PATH
    local root_helper="/proc/self/fd/${F284B_ROOT_HELPER_FD:-}"
    f284b_validate_project_helper_use ROOT_HELPER "${root_helper}" || {
        printf '%s\n' 'f284c-inner-root-helper-refused'; return 41;
    }
    f284b_source_reviewed_observers /sealed || {
        printf '%s\n' 'f284c-inner-observers-refused'; return 41;
    }
    declare -F observer_prefix_scope_is_safe >/dev/null || {
        printf '%s\n' 'f284c-inner-observer-symbol-refused'; return 41;
    }
    local runtime_parent_fd="${F284B_RUNTIME_PARENT_FD:-}" capture_parent_fd="${F284B_CAPTURE_PARENT_FD:-}"
    local runtime_identity capture_identity runtime_fd capture_fd data_fd prefix_fd
    f284b_parent_identity "${runtime_parent_fd}" "${F284B_RUNTIME_PARENT_DEVICE}" "${F284B_RUNTIME_PARENT_INODE}" || { printf '%s\n' 'f284c-inner-runtime-parent-refused'; return 41; }
    f284b_parent_identity "${capture_parent_fd}" "${F284B_CAPTURE_PARENT_DEVICE}" "${F284B_CAPTURE_PARENT_INODE}" || { printf '%s\n' 'f284c-inner-capture-parent-refused'; return 41; }
    f284b_open_fresh_root "${runtime_parent_fd}" "${F284B_RUNTIME_PARENT_DEVICE}" "${F284B_RUNTIME_PARENT_INODE}" \
        land-loaded-code-loaded-code-01-f284c "${root_helper}" || { printf '%s\n' 'f284c-inner-runtime-root-refused'; return 41; }
    runtime_fd="${F284B_NEW_ROOT_FD}"; runtime_identity="${F284B_NEW_ROOT_IDENTITY}"
    f284b_open_fresh_root "${capture_parent_fd}" "${F284B_CAPTURE_PARENT_DEVICE}" "${F284B_CAPTURE_PARENT_INODE}" \
        land-loaded-code-loaded-code-01-f284c "${root_helper}" || { printf '%s\n' 'f284c-inner-capture-root-refused'; return 41; }
    capture_fd="${F284B_NEW_ROOT_FD}"; capture_identity="${F284B_NEW_ROOT_IDENTITY}"
    export F284B_RUNTIME_FD="${runtime_fd}" F284B_RUNTIME_IDENTITY="${runtime_identity}"
    export F284B_CAPTURE_FD="${capture_fd}" F284B_CAPTURE_IDENTITY="${capture_identity}"
    f284b_mkdir_descriptor "${runtime_fd}" game-overlay 700 || { printf '%s\n' 'f284c-inner-overlay-dir-refused'; return 41; }
    F284B_OVERLAY_IDENTITY="$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/${runtime_fd}/game-overlay")"
    f284b_revalidate_overlay "${runtime_fd}" || { printf '%s\n' 'f284c-inner-overlay-reverify-refused'; return 41; }
    f284b_mkdir_descriptor "${runtime_fd}" compatdata 700 || { printf '%s\n' 'f284c-inner-compatdata-refused'; return 41; }
    f284b_mkdir_descriptor "${runtime_fd}" compatdata/pfx 700 || { printf '%s\n' 'f284c-inner-pfx-refused'; return 41; }
    f284b_mkdir_descriptor "${runtime_fd}" home 700 || { printf '%s\n' 'f284c-inner-home-refused'; return 41; }
    f284b_mkdir_descriptor "${runtime_fd}" 'compatdata/pfx/drive_c/users/steamuser/Documents/My Games/Skyrim.INI/SKSE' 700 || { printf '%s\n' 'f284c-inner-skse-dir-refused'; return 41; }
    exec {data_fd}< "/proc/self/fd/${runtime_fd}/compatdata" || { printf '%s\n' 'f284c-inner-data-fd-refused'; return 41; }
    exec {prefix_fd}< "/proc/self/fd/${runtime_fd}/compatdata/pfx" || { printf '%s\n' 'f284c-inner-prefix-fd-refused'; return 41; }
    f284b_bind_descriptor_contract "${runtime_fd}" "${capture_fd}" "${data_fd}" "${prefix_fd}" \
        "${runtime_identity}" "${capture_identity}" || { printf '%s\n' 'f284c-inner-bind-refused'; return 41; }
    f284b_copy_authenticated_fd /sealed/input-skse-loader "${F284B_OVERLAY_FD}" skse64_loader.exe \
        730c2743f6871fbaeb8606c1d3b7a55feca045c3d74858a41b0c6d03cd989fbc 225792 644 700 user || return 41
    f284b_copy_authenticated_fd /sealed/input-skyrim-image "${F284B_OVERLAY_FD}" SkyrimSE.exe \
        c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9 37157144 755 700 user || return 41
    f284b_mkdir_descriptor "${F284B_OVERLAY_FD}" Data 700 || return 41
    f284b_mkdir_descriptor "${F284B_OVERLAY_FD}" Data/SKSE 700 || return 41
    f284b_mkdir_descriptor "${F284B_OVERLAY_FD}" Data/SKSE/Plugins 700 || return 41
    f284b_copy_authenticated_fd /sealed/input-grassoracle "${F284B_OVERLAY_FD}" Data/SKSE/Plugins/GrassOracle.dll \
        3747bfcddc61bdcf8c1fd4010ff8a927f5a46056fb0ad9887514e3d731441f1b 1527296 755 700 user || return 41
    f284b_copy_authenticated_fd /sealed/input-address-library "${F284B_OVERLAY_FD}" Data/SKSE/Plugins/versionlib-1-6-1170-0.bin \
        c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452 795129 644 600 user || return 41
    f284b_mkdir_descriptor "${runtime_fd}" steam-client 700 || return 41
    f284b_mkdir_descriptor "${runtime_fd}" steam-client/linux64 700 || return 41
    f284b_mkdir_descriptor "${runtime_fd}" steam-client/linux32 700 || return 41
    f284b_mkdir_descriptor "${runtime_fd}" steam-client/files/bin 700 || return 41
    f284b_mkdir_descriptor "${runtime_fd}" steam-client/files/lib/wine/x86_64-unix 700 || return 41
    f284b_mkdir_descriptor "${runtime_fd}" steam-client/files/lib/wine/x86_64-windows 700 || return 41
    f284b_copy_authenticated_fd /sealed/input-steamclient64 "${runtime_fd}" steam-client/linux64/steamclient.so \
        abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7 46520512 755 755 user || return 41
    f284b_copy_authenticated_fd /sealed/input-steamclient32 "${runtime_fd}" steam-client/linux32/steamclient.so \
        79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b 48880896 755 755 user || return 41
    f284b_copy_authenticated_fd /sealed/input-wine64 "${runtime_fd}" steam-client/files/bin/wine64 \
        0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35 16904 755 755 user || return 41
    f284b_copy_authenticated_fd /sealed/input-wineserver "${runtime_fd}" steam-client/files/bin/wineserver \
        e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149 729712 755 755 user || return 41
    f284b_copy_authenticated_fd /sealed/input-ntdll-unix "${runtime_fd}" steam-client/files/lib/wine/x86_64-unix/ntdll.so \
        fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3 725048 555 555 user || return 41
    f284b_copy_authenticated_fd /sealed/input-ntdll-windows "${runtime_fd}" steam-client/files/lib/wine/x86_64-windows/ntdll.dll \
        99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f 1121318 555 555 user || return 41
    f284b_verify_staged_surface "${runtime_fd}" "${F284B_OVERLAY_FD}" || return 41
    printf '%s\n' 'f284c-real-parent-surface-reverified'
    # A direct inert child is placed in the actual held dedicated prefix. The
    # production cleanup routine observes and removes this exact child; no
    # process-group approximation is substituted.
    local runtime_root="/proc/self/fd/${runtime_fd}" prefix_root="/proc/self/fd/${runtime_fd}/compatdata"
    local prefix_pfx="/proc/self/fd/${runtime_fd}/compatdata/pfx" launcher_pid launcher_starttime
    local scanner_runtime_root="/proc/$$/fd/${runtime_fd}"
    local scanner_data_path="/proc/$$/fd/${runtime_fd}/compatdata"
    local scanner_prefix_path="/proc/$$/fd/${runtime_fd}/compatdata/pfx"
    export runtime_root prefix_root prefix_pfx
    (cd "${prefix_pfx}" && exec env -i PATH=/usr/bin:/bin HOME="${scanner_prefix_path}" \
        WINEPREFIX="${scanner_prefix_path}" STEAM_COMPAT_DATA_PATH="${scanner_data_path}" \
        F284C_INERT=1 /usr/bin/sleep 30) &
    launcher_pid="$!"; launcher_starttime="$(observer_process_starttime "${launcher_pid}" || true)"
    export launcher_pid launcher_starttime
    
    # The fresh synthetic prefix has no wineserver state. Route the shared
    # cleanup state machine through its exact-prefix scanner branch; the
    # child remains the direct child in the descriptor-rooted prefix.
    OBSERVER_PREFIX_INITIALIZED=0
    export OBSERVER_PREFIX_INITIALIZED
    if ! f284b_cleanup_owned_processes 1; then
        printf 'f284c-inner-cleanup-refused status=%s survivors=%s\n' \
            "${F284B_CLEANUP_STATUS:-failed}" "${F284B_SURVIVOR_COUNT:-1}"
        return 41
    fi
    [[ "${F284B_CLEANUP_STATUS:-failed}" == clean && "${F284B_SURVIVOR_COUNT:-1}" == 0 ]] || {
        printf 'f284c-inner-cleanup-status-refused status=%s survivors=%s\n' \
            "${F284B_CLEANUP_STATUS:-failed}" "${F284B_SURVIVOR_COUNT:-1}"
        return 41
    }
    printf '%s\n' 'f284c-inner-prefix-clean'
    # Remove only the two exact leaves created above, relative to their held
    # parents, and prove that no runtime/capture root remains.
    /usr/bin/find -P "/proc/self/fd/${runtime_parent_fd}/land-loaded-code-loaded-code-01-f284c" -depth -mindepth 1 -exec /usr/bin/rm -rf -- {} + 2>/dev/null || return 41
    /usr/bin/find -P "/proc/self/fd/${capture_parent_fd}/land-loaded-code-loaded-code-01-f284c" -depth -mindepth 1 -exec /usr/bin/rm -rf -- {} + 2>/dev/null || return 41
    /usr/bin/rmdir -- "/proc/self/fd/${runtime_parent_fd}/land-loaded-code-loaded-code-01-f284c" || return 41
    /usr/bin/rmdir -- "/proc/self/fd/${capture_parent_fd}/land-loaded-code-loaded-code-01-f284c" || return 41
    [[ ! -e "/proc/self/fd/${runtime_parent_fd}/land-loaded-code-loaded-code-01-f284c" &&
        ! -e "/proc/self/fd/${capture_parent_fd}/land-loaded-code-loaded-code-01-f284c" ]] || return 41
    printf '%s\n' 'f284c-real-parent-prefix-zero-survivors'
    printf '%s\n' '{"schema":2844,"mode":"f284c-real-parent","contract":"ogc-f284c-real-parent-v1","runtime_launched":false,"staging_integration":true,"retry_performed":false,"scope":"actual-user-service-cgroup","lock":"descriptor-broker-held","roots":"descriptor-rooted-fresh-private-parent-roots","surface":"production-shaped-exact-reverified","prefix":"synthetic-held-dedicated-prefix-zero-survivors","cleanup":"f284b-cleanup-owned-processes-exact-zero","runtime":"not-admitted"}'
    return 0
}

# F-284C staging-only continuation.  The native caller authenticates the
# private-input memfds and the manager/bwrap verifier checks them again before
# this function is parsed.  This function therefore sees only /sealed input
# mounts; it never resolves the public project tree or a private source
# pathname.  It stages the production-shaped overlay/runtime surface, runs
# the existing sealed prefix scanner through f284b_fixture_lifecycle_sealed,
# and terminates before any runtime executable is admitted.
f284b_f284c_staging_sealed()
{
    [[ "${F284B_F284C_STAGING_MODE:-0}" == 1 &&
        "${F284B_SEALED_COMPONENT_ROOT:-}" == /sealed &&
        "${F284B_MANIFEST_PATH:-}" == /sealed/manifest ]] || return 41
    for path in /sealed/manifest /sealed/project-f284b-lifecycle \
        /sealed/project-descriptor-io /sealed/project-cgroup-scope-shell \
        /sealed/project-lifecycle /sealed/project-land-private-root; do
        [[ -f "${path}" && ! -L "${path}" ]] || return 41
    done
    printf '%s\n' 'f284c-staging-started'
    local runtime_fd stage_fd source_fd path source mode size sha
    local runtime_identity runtime_device runtime_inode
    /usr/bin/chmod 700 /runtime || return 41
    exec {runtime_fd}< /runtime || return 41
    runtime_identity="$(/usr/bin/stat -Lc '%d:%i:%u:%a' "/proc/self/fd/${runtime_fd}")" || return 41
    [[ "${runtime_identity}" =~ ^[0-9]+:[0-9]+:$(/usr/bin/id -u):700$ ]] || return 41
    runtime_device="${runtime_identity%%:*}"
    runtime_inode="${runtime_identity#*:}"
    local io=/sealed/project-descriptor-io
    local io_uid; io_uid="$(/usr/bin/id -u)"
    f284c_mkdir() {
        /usr/bin/python3 -I "${io}" mkdir --destination-fd "$1" --name "$2" --mode "$3"
    }
    f284c_copy() {
        local label="$1" destination_fd="$2" destination_name="$3"
        local expected_sha="$4" expected_size="$5" expected_source_mode="$6"
        case "${label}" in
            input-address-library) source=/sealed/input-address-library ;;
            input-skse-loader) source=/sealed/input-skse-loader ;;
            input-skyrim-image) source=/sealed/input-skyrim-image ;;
            input-proton) source=/sealed/input-proton ;;
            input-grassoracle) source=/sealed/input-grassoracle ;;
            input-steamclient32) source=/sealed/input-steamclient32 ;;
            input-steamclient64) source=/sealed/input-steamclient64 ;;
            input-wine64) source=/sealed/input-wine64 ;;
            input-wineserver) source=/sealed/input-wineserver ;;
            input-ntdll-unix) source=/sealed/input-ntdll-unix ;;
            input-ntdll-windows) source=/sealed/input-ntdll-windows ;;
            *) return 1 ;;
        esac
        exec {source_fd}<"${source}" || return 1
        if ! /usr/bin/python3 -I "${io}" copy --source-fd "${source_fd}" \
            --destination-fd "${destination_fd}" --name "${destination_name}" \
            --sha256 "${expected_sha}" --size "${expected_size}" \
            --source-mode "${expected_source_mode}" --destination-mode "$7" \
            --uid "${io_uid}"; then
            exec {source_fd}<&-
            return 1
        fi
        exec {source_fd}<&-
    }
    f284c_verify() {
        /usr/bin/python3 -I "${io}" verify --root-fd "$1" --name "$2" \
            --kind "$3" --uid "${io_uid}" --mode "$4" --size "${5:-0}" \
            --sha256 "${6:-0000000000000000000000000000000000000000000000000000000000000000}"
    }
    # Every destination is descriptor-relative and owner-only.  The staged
    # root itself is private namespace tmpfs; teardown removes it with the
    # namespace rather than publishing any private bytes to the host.
    f284c_mkdir "${runtime_fd}" f284c-staging 700 || return 41
    exec {stage_fd}< /proc/self/fd/${runtime_fd}/f284c-staging || return 41
    f284c_mkdir "${stage_fd}" game-overlay 700 || return 41
    f284c_mkdir "${stage_fd}" compatdata 700 || return 41
    f284c_mkdir "${stage_fd}" compatdata/pfx 700 || return 41
    f284c_mkdir "${stage_fd}" home 700 || return 41
    f284c_mkdir "${stage_fd}" compatdata/pfx/drive_c/users/steamuser/Documents/My\ Games/Skyrim.INI/SKSE 700 || return 41
    f284c_mkdir "${stage_fd}" steam-client 700 || return 41
    f284c_mkdir "${stage_fd}" steam-client/linux64 700 || return 41
    f284c_mkdir "${stage_fd}" steam-client/linux32 700 || return 41
    f284c_mkdir "${stage_fd}" steam-client/files 700 || return 41
    f284c_mkdir "${stage_fd}" steam-client/files/bin 700 || return 41
    f284c_mkdir "${stage_fd}" steam-client/files/lib 700 || return 41
    f284c_mkdir "${stage_fd}" steam-client/files/lib/wine 700 || return 41
    f284c_mkdir "${stage_fd}" steam-client/files/lib/wine/x86_64-unix 700 || return 41
    f284c_mkdir "${stage_fd}" steam-client/files/lib/wine/x86_64-windows 700 || return 41
    local overlay_fd
    exec {overlay_fd}< /proc/self/fd/${stage_fd}/game-overlay || return 41
    f284c_mkdir "${overlay_fd}" Data 700 || return 41
    f284c_mkdir "${overlay_fd}" Data/SKSE 700 || return 41
    f284c_mkdir "${overlay_fd}" Data/SKSE/Plugins 700 || return 41
    f284c_copy input-skse-loader "${overlay_fd}" skse64_loader.exe \
        730c2743f6871fbaeb8606c1d3b7a55feca045c3d74858a41b0c6d03cd989fbc 225792 644 700 || return 41
    f284c_copy input-skyrim-image "${overlay_fd}" SkyrimSE.exe \
        c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9 37157144 755 700 || return 41
    f284c_copy input-grassoracle "${overlay_fd}" Data/SKSE/Plugins/GrassOracle.dll \
        3747bfcddc61bdcf8c1fd4010ff8a927f5a46056fb0ad9887514e3d731441f1b 1527296 755 700 || return 41
    f284c_copy input-address-library "${overlay_fd}" Data/SKSE/Plugins/versionlib-1-6-1170-0.bin \
        c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452 795129 644 600 || return 41
    f284c_copy input-steamclient64 "${stage_fd}" steam-client/linux64/steamclient.so \
        abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7 46520512 755 755 || return 41
    f284c_copy input-steamclient32 "${stage_fd}" steam-client/linux32/steamclient.so \
        79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b 48880896 755 755 || return 41
    f284c_copy input-wine64 "${stage_fd}" steam-client/files/bin/wine64 \
        0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35 16904 755 755 || return 41
    f284c_copy input-wineserver "${stage_fd}" steam-client/files/bin/wineserver \
        e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149 729712 755 755 || return 41
    f284c_copy input-ntdll-unix "${stage_fd}" steam-client/files/lib/wine/x86_64-unix/ntdll.so \
        fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3 725048 555 555 || return 41
    f284c_copy input-ntdll-windows "${stage_fd}" steam-client/files/lib/wine/x86_64-windows/ntdll.dll \
        99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f 1121318 555 555 || return 41
    # Gamescope and Proton are authenticated private-input roles but neither
    # is copied or executed: this is the explicit no-runtime boundary.
    for input in address-library gamescope ntdll-unix ntdll-windows proton skse-loader \
        skyrim-image steamclient32 steamclient64 wine64 wineserver; do
        [[ -f "/sealed/input-${input}" && ! -L "/sealed/input-${input}" ]] || return 41
    done
    for path in game-overlay compatdata compatdata/pfx home \
        compatdata/pfx/drive_c/users/steamuser/Documents/My\ Games/Skyrim.INI/SKSE; do
        f284c_verify "${stage_fd}" "${path}" directory 700 || return 41
    done
    for path in Data Data/SKSE Data/SKSE/Plugins; do
        f284c_verify "${overlay_fd}" "${path}" directory 700 || return 41
    done
    f284c_verify "${overlay_fd}" skse64_loader.exe file 700 225792 \
        730c2743f6871fbaeb8606c1d3b7a55feca045c3d74858a41b0c6d03cd989fbc || return 41
    f284c_verify "${overlay_fd}" SkyrimSE.exe file 700 37157144 \
        c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9 || return 41
    f284c_verify "${overlay_fd}" Data/SKSE/Plugins/GrassOracle.dll file 700 1527296 \
        3747bfcddc61bdcf8c1fd4010ff8a927f5a46056fb0ad9887514e3d731441f1b || return 41
    f284c_verify "${overlay_fd}" Data/SKSE/Plugins/versionlib-1-6-1170-0.bin file 600 795129 \
        c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452 || return 41
    f284c_verify "${stage_fd}" steam-client/linux64/steamclient.so file 755 46520512 \
        abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7 || return 41
    f284c_verify "${stage_fd}" steam-client/linux32/steamclient.so file 755 48880896 \
        79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b || return 41
    f284c_verify "${stage_fd}" steam-client/files/bin/wine64 file 755 16904 \
        0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35 || return 41
    f284c_verify "${stage_fd}" steam-client/files/bin/wineserver file 755 729712 \
        e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149 || return 41
    f284c_verify "${stage_fd}" steam-client/files/lib/wine/x86_64-unix/ntdll.so file 555 725048 \
        fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3 || return 41
    f284c_verify "${stage_fd}" steam-client/files/lib/wine/x86_64-windows/ntdll.dll file 555 1121318 \
        99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f || return 41
    printf '%s\n' 'f284c-staging-surface-verified'
    # This invokes the existing sealed lifecycle and its real scanner/capture
    # code against the namespace's private synthetic prefix.  It never sees
    # or opens the staged host paths above.
    F284B_JOINED_DESCENDANT_MODE=normal f284b_fixture_lifecycle_sealed || return 41
    exec {overlay_fd}<&- || return 41
    exec {stage_fd}<&- || return 41
    exec {runtime_fd}<&- || return 41
    printf '%s\n' '{"schema":2843,"mode":"f284c-staging-layout","contract":"ogc-f284c-staging-layout-v1","runtime_launched":false,"staging_layout":true,"retry_performed":false,"private_inputs":11,"grassoracle_artifact":"authenticated","staged_surface":"exact-reverified","prefix":"sealed-synthetic-zero-survivors","runtime":"not-admitted","cleanup":"namespace-private-roots-closed"}'
    return 0
}

f284b_fixture_lifecycle()
{
    # Process-free fixture: the same shell sequence is exercised with
    # project-owned stubs for host-only cgroup bootstrap and scanner. It
    # records the call sequence and measured (stub-provided) survivor set.
    local root="${1:?project root required}" trace=""
    if [[ "${F284B_SEALED_LIFECYCLE_MODE:-0}" == 1 ]]; then
        f284b_fixture_lifecycle_sealed
        return $?
    fi
    # Select the inert mode before any helper hold.  This is the only place
    # where deriving the runner identity from its current fixture pathname is
    # allowed; production admission must obtain it from the held packet.
    F284B_FIXTURE_MODE=1
    # Use the production held-source admission before installing inert
    # callbacks.  This keeps fixture execution from becoming a pathname-only
    # exception to the real helper authentication boundary.
    f284b_hold_project_helpers "${root}" || return 1
    if [[ -z "${F284B_RUNNER_SHA256:-}" ]]; then
        local fixture_runner="${root}/scripts/run-oracle-loaded-code-attestation-isolated.sh"
        local fixture_runner_stat
        fixture_runner_stat="$(stat -Lc '%s:%u:%a' -- "${fixture_runner}" 2>/dev/null || true)"
        F284B_RUNNER_SIZE="${fixture_runner_stat%%:*}"
        F284B_RUNNER_SHA256="$(sha256sum -- "${fixture_runner}" 2>/dev/null | awk '{print $1}')"
        F284B_RUNNER_PATH="${fixture_runner}"
        export F284B_RUNNER_SIZE F284B_RUNNER_SHA256 F284B_RUNNER_PATH
    fi
    f284b_source_reviewed_observers "${root}" || return 1
    observer_scope_bootstrap() { trace="${trace}bootstrap,"; return 0; }
    observer_scope_validate_and_hold() { trace="${trace}hold,"; return 0; }
    observer_enable_cgroup_scope() { trace="${trace}enable,"; OBSERVER_CGROUP_SCOPE_ENABLED=1; return 0; }
    observer_register_sensitive_fd() { trace="${trace}fd,"; return 0; }
    observer_runner_cleanup() {
        trace="${trace}cleanup,"
        if [[ "${F284B_FIXTURE_FAILURE:-}" == cleanup ]]; then
            OBSERVER_PREFIX_IDENTITIES=("fixture-survivor")
            return 1
        fi
        OBSERVER_PREFIX_IDENTITIES=(); return 0
    }
    observer_prefix_scan() {
        trace="${trace}scan,"
        if [[ "${F284B_FIXTURE_FAILURE:-}" == reparent ]]; then
            OBSERVER_PREFIX_IDENTITIES=("fixture-reparented-survivor")
            return 1
        fi
        [[ "${F284B_FIXTURE_FAILURE:-}" == cleanup ]] || OBSERVER_PREFIX_IDENTITIES=()
        return 0
    }
    f284b_publish_runner_and_lifecycle() {
        trace="${trace}terminal-first,"
        [[ "${F284B_FIXTURE_FAILURE:-}" != publication ]]
    }
    # Use the same scope-admission function as the gated real path. The
    # injected stubs make this a deterministic, process-free transition.
    f284b_admit_observer_scope "${root}/scripts/run-oracle-loaded-code-attestation-isolated.sh" \
        loaded-code-01 fixture fixture || return 1
    observer_register_sensitive_fd 9 || return 1
    local cleanup_status=clean publication_status=complete
    f284b_cleanup_owned_processes 1 || cleanup_status=failed
    local cleanup_trace="${trace}"
    # The real path clears its trap after this explicit cleanup. This second
    # call models an EXIT-trap race and must not invoke the shared cleanup a
    # second time or mutate its measured survivor evidence.
    f284b_cleanup_owned_processes 1 || true
    [[ "${trace}" == "${cleanup_trace}" ]] || return 1
    if [[ "${cleanup_status}" == clean ]]; then
        f284b_publish_runner_and_lifecycle 9 fixture fixture fixture complete 0 clean 0 none || publication_status=failed
    else
        publication_status=not-attempted
    fi
    [[ "${trace}" == bootstrap,hold,enable,fd,cleanup,scan,* ]] || return 1
    if [[ -z "${F284B_FIXTURE_FAILURE:-}" ]]; then
        [[ "${cleanup_status}" == clean && "${publication_status}" == complete &&
            "${trace}" == bootstrap,hold,enable,fd,cleanup,scan,terminal-first, ]] || return 1
    fi
    printf '%s\n' "{\"schema\":2841,\"mode\":\"fixture\",\"native_execution\":false,\"cleanup_status\":\"${cleanup_status}\",\"publication_status\":\"${publication_status}\",\"survivor_count\":${F284B_SURVIVOR_COUNT:-1},\"terminal_first\":true,\"runtime_launched\":false,\"trace\":\"${trace%,}\"}"
    [[ "${cleanup_status}" == clean && "${publication_status}" == complete ]]
}

# The descriptor broker executes this source through /proc/self/fd and passes
# this private continuation marker.  It is deliberately handled only here,
# after the broker has acquired the canonical lock and authenticated the
# source bytes; ordinary sourcing by the public runner never enters it.
if [[ "${1:-}" == --f284b-lock-inner ]]; then
    shift
    f284b_future_real_launch_locked "$@"
    exit $?
fi
if [[ "${1:-}" == --f284c-real-parent-inner ]]; then
    shift
    f284b_f284c_real_parent_locked "$@"
    exit $?
fi
