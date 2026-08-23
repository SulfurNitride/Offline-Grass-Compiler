#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "${project_root}/scripts/observer-process-lifecycle.sh"
temporary="$(mktemp -d)"
trap 'set +e; [[ -n "${owned_pid:-}" ]] && kill -KILL "${owned_pid}" 2>/dev/null; [[ -n "${external_pid:-}" ]] && kill -KILL "${external_pid}" 2>/dev/null; [[ -n "${other_pid:-}" ]] && kill -KILL "${other_pid}" 2>/dev/null; wait 2>/dev/null; rm -rf -- "${temporary}"' EXIT
runner_script="${project_root}/scripts/run-oracle-collision-isolated.sh"
grep -q '^OBSERVER_PREFIX_INITIALIZED=0$' "${runner_script}"
grep -q '^OBSERVER_PREFIX_INITIALIZED=1$' "${runner_script}"
if grep -q '^observer_prefix_initialized=' "${runner_script}"; then
    echo "runner still uses the ignored lowercase prefix state" >&2
    exit 1
fi

if sed -n '/^observer_signal_exact_prefix_identities()/,/^observer_wait_prefix_quiescence()/p' \
    "${project_root}/scripts/observer-process-lifecycle.sh" |
    grep -Eq '(^|[[:space:]])kill([[:space:]]|$)'; then
    echo "exact-prefix signaling contains a numeric kill fallback" >&2
    exit 1
fi

runtime_root="${temporary}/collision-loader-test"
prefix_root="${runtime_root}/compatdata"
prefix_pfx="${prefix_root}/pfx"
mkdir -p "${prefix_pfx}" "${runtime_root}/work"
fake_wineserver="${temporary}/wineserver"
cat >"${fake_wineserver}" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
printf '%s\n' "$1" >>"${OBSERVER_TEST_WINESERVER_LOG}"
printf 'env:%s:%s\n' "${WINEPREFIX}" "${STEAM_COMPAT_DATA_PATH}" >>"${OBSERVER_TEST_WINESERVER_LOG}"
if [[ "${OBSERVER_TEST_WINESERVER_DELAY:-0}" != 0 &&
    ( -z "${OBSERVER_TEST_WINESERVER_DELAY_ACTION:-}" ||
      "${OBSERVER_TEST_WINESERVER_DELAY_ACTION}" == "$1" ) ]]; then
    sleep "${OBSERVER_TEST_WINESERVER_DELAY}"
fi
if [[ "${OBSERVER_TEST_WINESERVER_NONZERO_ACTION:-}" == "$1" ]]; then
    exit 7
fi
EOF
chmod 700 "${fake_wineserver}"

export OBSERVER_CURRENT_UID="$(id -u)"
export OBSERVER_CLEANUP_INTERVAL_SECONDS=0.02
export OBSERVER_WINESERVER_GRACE_TICKS=4
export OBSERVER_CLEANUP_TERM_GRACE_TICKS=4
export OBSERVER_CLEANUP_KILL_GRACE_TICKS=4
export OBSERVER_TEST_WINESERVER_LOG="${temporary}/wineserver.log"
wineserver_bin="${fake_wineserver}"
OBSERVER_PREFIX_INITIALIZED=1

reset_case()
{
    : >"${OBSERVER_TEST_WINESERVER_LOG}"
    rm -rf -- "${runtime_root}/work"
    mkdir -p "${prefix_pfx}" "${runtime_root}/work"
    unset owned_pid external_pid other_pid
}

assert_zero_exact()
{
    observer_prefix_scope_is_safe "${runtime_root}" "${prefix_root}" "${prefix_pfx}"
    observer_prefix_scan
    [[ "${#OBSERVER_PREFIX_IDENTITIES[@]}" == 0 ]]
}

run_successful_cleanup()
{
    reset_case
    observer_cleanup_dedicated_prefix
    grep -qx -- '-k' "${OBSERVER_TEST_WINESERVER_LOG}"
    grep -qx -- '-w' "${OBSERVER_TEST_WINESERVER_LOG}"
    grep -qF -- "env:${prefix_pfx}:${prefix_root}" "${OBSERVER_TEST_WINESERVER_LOG}"
    assert_zero_exact
}

run_nonzero_helper_with_exact_zero_is_success()
{
    reset_case
    export OBSERVER_TEST_WINESERVER_NONZERO_ACTION=-k
    if ! observer_cleanup_dedicated_prefix; then
        echo "nonzero idle wineserver action incorrectly failed exact-zero cleanup" >&2
        return 1
    fi
    assert_zero_exact
    OBSERVER_RUNNER_CLEANUP_DONE=1
    OBSERVER_RUNNER_CLEANUP_STATUS=0
    if ! observer_remove_runtime_root_after_cleanup; then
        echo "exact-zero cleanup did not permit guarded root removal" >&2
        return 1
    fi
    [[ ! -e "${runtime_root}" && ! -L "${runtime_root}" ]]
    unset OBSERVER_TEST_WINESERVER_NONZERO_ACTION
}

run_delayed_service_cleanup()
{
    reset_case
    export OBSERVER_TEST_WINESERVER_DELAY=0.03
    env WINEPREFIX="${prefix_pfx}" STEAM_COMPAT_DATA_PATH="${prefix_root}" \
        bash -c 'sleep 30' &
    owned_pid="$!"
    sleep 0.05
    owned_environment="$(tr '\0' '\n' <"/proc/${owned_pid}/environ")"
    [[ "${owned_environment}" == *"WINEPREFIX=${prefix_pfx}"* ]]
    [[ "${owned_environment}" == *"STEAM_COMPAT_DATA_PATH=${prefix_root}"* ]]
    env WINEPREFIX="${prefix_pfx}" STEAM_COMPAT_DATA_PATH="${prefix_root}" \
        python3 -c 'import time; time.sleep(30)' &
    external_pid="$!"
    sleep 0.05
    external_environment="$(tr '\0' '\n' <"/proc/${external_pid}/environ")"
    [[ "${external_environment}" == *"WINEPREFIX=${prefix_pfx}"* ]]
    [[ "${external_environment}" == *"STEAM_COMPAT_DATA_PATH=${prefix_root}"* ]]
    observer_cleanup_dedicated_prefix
    wait "${owned_pid}" 2>/dev/null || true
    wait "${external_pid}" 2>/dev/null || true
    assert_zero_exact
    unset OBSERVER_TEST_WINESERVER_DELAY
}

run_term_ignoring_cleanup()
{
    reset_case
    env WINEPREFIX="${prefix_pfx}" STEAM_COMPAT_DATA_PATH="${prefix_root}" \
        bash -c 'trap "" TERM; while :; do sleep 0.02; done' >/dev/null 2>&1 &
    owned_pid="$!"
    observer_cleanup_dedicated_prefix
    wait "${owned_pid}" 2>/dev/null || true
    assert_zero_exact
}

run_deleted_cwd_cleanup()
{
    reset_case
    env WINEPREFIX="${prefix_pfx}" STEAM_COMPAT_DATA_PATH="${prefix_root}" \
        bash -c "cd '${runtime_root}/work'; while :; do sleep 0.02; done" >/dev/null 2>&1 &
    owned_pid="$!"
    rm -rf -- "${runtime_root}/work"
    observer_cleanup_dedicated_prefix
    wait "${owned_pid}" 2>/dev/null || true
    assert_zero_exact
}

run_unrelated_prefix_survives()
{
    reset_case
    other_root="${temporary}/unrelated"
    other_data="${other_root}/compatdata"
    other_pfx="${other_data}/pfx"
    mkdir -p "${other_pfx}"
    env WINEPREFIX="${other_pfx}" STEAM_COMPAT_DATA_PATH="${other_data}" \
        bash -c 'sleep 30' &
    other_pid="$!"
    observer_cleanup_dedicated_prefix
    kill -0 "${other_pid}"
    kill -TERM "${other_pid}" 2>/dev/null || true
    wait "${other_pid}" 2>/dev/null || true
}

run_runtime_cwd_mismatch_blocks_removal()
{
    reset_case
    ambiguous_work="${runtime_root}/ambiguous-work"
    mkdir -p "${ambiguous_work}"
    other_root="${temporary}/other-runtime"
    other_data="${other_root}/compatdata"
    other_pfx="${other_data}/pfx"
    mkdir -p "${other_pfx}"
    env WINEPREFIX="${other_pfx}" STEAM_COMPAT_DATA_PATH="${other_data}" \
        bash -c "cd '${ambiguous_work}'; while :; do sleep 0.02; done" \
        >/dev/null 2>&1 &
    other_pid="$!"
    if observer_cleanup_dedicated_prefix; then
        echo "runtime-cwd ownership ambiguity unexpectedly succeeded" >&2
        return 1
    fi
    OBSERVER_RUNNER_CLEANUP_DONE=1
    OBSERVER_RUNNER_CLEANUP_STATUS=0
    if observer_remove_runtime_root_after_cleanup; then
        echo "runtime-cwd ambiguity unexpectedly allowed root removal" >&2
        return 1
    fi
    kill -TERM "${other_pid}" 2>/dev/null || true
    wait "${other_pid}" 2>/dev/null || true
    unset other_pid
}

run_cleanup_failure_preserves_root()
{
    reset_case
    fake_scan="${temporary}/refusing-scanner.py"
    cat >"${fake_scan}" <<'EOF'
#!/usr/bin/env python3
raise SystemExit(3)
EOF
    chmod 700 "${fake_scan}"
    OBSERVER_PREFIX_SCAN_TOOL="${fake_scan}"
    export OBSERVER_TEST_WINESERVER_DELAY=30
    export OBSERVER_TEST_WINESERVER_DELAY_ACTION=-k
    OBSERVER_RUNNER_CLEANUP_DONE=0
    OBSERVER_RUNNER_CLEANUP_RUNNING=0
    OBSERVER_RUNNER_CLEANUP_STATUS=125
    launcher_pid=""
    external_capture_pid=""
    external_capture_complete=1
    capture_loaded_window=0
    diagnose_process_ownership=0
    capture_directory="${runtime_root}/capture"
    mkdir -p "${capture_directory}"
    if observer_runner_cleanup 0; then
        echo "hanging wineserver cleanup unexpectedly succeeded" >&2
        return 1
    fi
    if observer_remove_runtime_root_after_cleanup; then
        echo "failed cleanup unexpectedly allowed runtime-root removal" >&2
        return 1
    fi
    [[ -d "${runtime_root}" ]]
    if grep -qx -- '-w' "${OBSERVER_TEST_WINESERVER_LOG}"; then
        echo "timed-out wineserver helper launched a second helper" >&2
        return 1
    fi
    if [[ -n "${OBSERVER_WINESERVER_HELPER_PID:-}" ]]; then
        kill -KILL "${OBSERVER_WINESERVER_HELPER_PID}" 2>/dev/null || true
        wait "${OBSERVER_WINESERVER_HELPER_PID}" 2>/dev/null || true
    fi
    unset OBSERVER_WINESERVER_HELPER_PID OBSERVER_WINESERVER_HELPER_STARTTIME
    unset OBSERVER_TEST_WINESERVER_DELAY
    unset OBSERVER_TEST_WINESERVER_DELAY_ACTION
    OBSERVER_PREFIX_SCAN_TOOL="${project_root}/scripts/observer-prefix-process-scan.py"
}

run_runner_cleanup_before_prefix_creation()
{
    reset_case
    rm -rf -- "${prefix_root}"
    OBSERVER_PREFIX_INITIALIZED=0
    OBSERVER_RUNNER_CLEANUP_DONE=0
    OBSERVER_RUNNER_CLEANUP_RUNNING=0
    OBSERVER_RUNNER_CLEANUP_STATUS=125
    launcher_pid=""
    external_capture_pid=""
    if ! observer_runner_cleanup 0; then
        echo "pre-prefix runner cleanup unexpectedly failed" >&2
        return 1
    fi
    if [[ -s "${OBSERVER_TEST_WINESERVER_LOG}" ]]; then
        echo "pre-prefix cleanup invoked wineserver before initialization" >&2
        return 1
    fi
    if ! observer_runner_cleanup 0; then
        echo "pre-prefix cleanup was not idempotent" >&2
        return 1
    fi
}

run_runner_cleanup_after_prefix_creation_is_idempotent()
{
    reset_case
    OBSERVER_PREFIX_INITIALIZED=1
    OBSERVER_RUNNER_CLEANUP_DONE=0
    OBSERVER_RUNNER_CLEANUP_RUNNING=0
    OBSERVER_RUNNER_CLEANUP_STATUS=125
    launcher_pid=""
    external_capture_pid=""
    observer_runner_cleanup 0
    [[ "$(grep -c -- '^-k$' "${OBSERVER_TEST_WINESERVER_LOG}")" == 1 ]]
    [[ "$(grep -c -- '^-w$' "${OBSERVER_TEST_WINESERVER_LOG}")" == 1 ]]
    if ! observer_runner_cleanup 0; then
        echo "post-prefix cleanup was not idempotent" >&2
        return 1
    fi
    [[ "$(grep -c -- '^-k$' "${OBSERVER_TEST_WINESERVER_LOG}")" == 1 ]]
    [[ "$(grep -c -- '^-w$' "${OBSERVER_TEST_WINESERVER_LOG}")" == 1 ]]

    OBSERVER_RUNNER_CLEANUP_DONE=0
    OBSERVER_RUNNER_CLEANUP_RUNNING=1
    if observer_runner_cleanup 0; then
        echo "reentrant cleanup unexpectedly proceeded" >&2
        return 1
    fi
    OBSERVER_RUNNER_CLEANUP_RUNNING=0
}

run_successful_cleanup
run_nonzero_helper_with_exact_zero_is_success
run_delayed_service_cleanup
run_term_ignoring_cleanup
run_deleted_cwd_cleanup
run_unrelated_prefix_survives
run_runtime_cwd_mismatch_blocks_removal
run_cleanup_failure_preserves_root
run_runner_cleanup_before_prefix_creation
run_runner_cleanup_after_prefix_creation_is_idempotent

echo "Observer exact-prefix cleanup tests passed"
