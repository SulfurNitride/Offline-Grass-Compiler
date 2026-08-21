#!/usr/bin/env bash

# Shared bounded cleanup/finalization state machine for the isolated REFR
# runner.  The caller supplies the private paths, security() wrapper, and
# capture/discovery state.  This file deliberately has no set -e so every
# diagnostic step can fail closed without skipping later preservation work.

refr_pid_reaped_or_gone()
{
    local pid="$1" state
    if ! kill -0 "${pid}" >/dev/null 2>&1; then
        return 0
    fi
    if [[ ! -r "/proc/${pid}/stat" ]]; then
        return 0
    fi
    state="$(awk '{print $3}' "/proc/${pid}/stat" 2>/dev/null || true)"
    [[ "${state}" == Z ]]
}

remove_runtime_root()
{
    if [[ ! -d "${runtime_root}" || -L "${runtime_root}" ]]; then
        return 0
    fi
    local resolved
    resolved="$(realpath -e -- "${runtime_root}" 2>/dev/null || true)"
    if [[ -z "${resolved}" || "${resolved}" != "${runtime_private}/"* ||
        "$(dirname -- "${resolved}")" != "${runtime_private}" ]]; then
        return 1
    fi
    security remove-child "${runtime_private}" "${resolved}" \
        "${runtime_private_snapshot}" "${runtime_root_snapshot}" >/dev/null 2>&1
}

cleanup()
{
    local alive=0
    local wineserver_status=125
    process_cleanup_complete=0
    if [[ -n "${launcher_pid}" ]]; then
        if [[ -n "${timeout_bin:-}" ]]; then
            if timeout --foreground --kill-after=1s 5s env \
                WINEPREFIX="${prefix_pfx}" "${wineserver_bin}" -k >/dev/null 2>&1; then
                wineserver_status=0
            else
                wineserver_status=$?
            fi
        else
            wineserver_status=127
        fi
        # Allow the exact runner-owned gamescope PID to finish redirected
        # output after the dedicated wineserver has been stopped.
        for _ in $(seq 1 50); do
            if refr_pid_reaped_or_gone "${launcher_pid}"; then
                break
            fi
            alive=1
            sleep 0.1
        done
        if [[ "${alive}" == 1 ]] && ! refr_pid_reaped_or_gone "${launcher_pid}"; then
            kill "${launcher_pid}" >/dev/null 2>&1 || true
            for _ in $(seq 1 20); do
                if refr_pid_reaped_or_gone "${launcher_pid}"; then
                    break
                fi
                sleep 0.1
            done
        fi
        if ! refr_pid_reaped_or_gone "${launcher_pid}"; then
            kill -KILL "${launcher_pid}" >/dev/null 2>&1 || true
            for _ in $(seq 1 20); do
                if refr_pid_reaped_or_gone "${launcher_pid}"; then
                    break
                fi
                sleep 0.1
            done
        fi
        if refr_pid_reaped_or_gone "${launcher_pid}"; then
            if wait "${launcher_pid}" >/dev/null 2>&1; then
                launcher_status=0
            else
                launcher_status=$?
            fi
            launcher_pid=""
        else
            launcher_status=124
        fi
    else
        launcher_status=0
        wineserver_status=0
    fi
    cleanup_status="${wineserver_status}"
    if [[ "${wineserver_status}" == 0 && -z "${launcher_pid}" ]] &&
        ! pgrep -af "${runtime_root}/" >/dev/null 2>&1; then
        process_cleanup_complete=1
    fi
}

refr_secure_write_verified()
{
    local destination="$1" root="$2" root_snapshot="$3" content="$4"
    local identity digest
    if ! identity="$(printf '%s' "${content}" | security secure-write \
        "${destination}" "${root}" "${root_snapshot}" 2>/dev/null)" ||
        [[ -z "${identity}" ]]; then
        return 1
    fi
    if ! digest="$(sha256sum "${destination}" 2>/dev/null)"; then
        return 1
    fi
    digest="${digest%% *}"
    security verify-file "${destination}" "${identity}" "${digest}" >/dev/null 2>&1
}

refr_build_manifest_inputs()
{
    manifest_names=(RunnerMetadata.json)
    for expected_artifact in gamescope.log GrassOracle.log Skyrim.ini SkyrimPrefs.ini; do
        artifact="${capture_directory}/${expected_artifact}"
        if [[ -f "${artifact}" && ! -L "${artifact}" ]]; then
            manifest_names+=("${expected_artifact}")
        fi
    done
}

refr_write_manifest()
{
    local hashes
    refr_build_manifest_inputs
    if ! hashes="$(cd "${capture_directory}" && sha256sum "${manifest_names[@]}" 2>/dev/null)" ||
        [[ -z "${hashes}" ]]; then
        return 1
    fi
    if ! refr_secure_write_verified "${capture_directory}/SHA256SUMS" \
        "${capture_directory}" "${capture_directory_snapshot}" "${hashes}"; then
        return 1
    fi
    security verify-manifest "${capture_directory}/SHA256SUMS" \
        "${capture_directory}" "${manifest_names[@]}" >/dev/null 2>&1
}

refr_write_metadata()
{
    local content
    content="$(printf '{"runtime":"1.6.1170.0","executable_sha256":"%s","address_library_sha256":"%s","capture_complete":%s,"manifest_complete":%s,"failure_stage":"%s","launcher_status":%s,"cleanup_status":%s,"launch_observed":%s,"oracle_log_found":%s,"oracle_log_preserved":%s,"oracle_discovery_status":"%s","completion_marker_found":%s,"schema_record_found":%s,"gamescope_log_found":%s,"ini_found":%s,"prefs_found":%s,"required_artifacts_valid":%s,"cleanup_complete":%s}\n' \
        "${exe_hash}" "${address_hash}" "${capture_complete}" "${manifest_complete}" \
        "${run_failure_stage}" "${launcher_status}" "${cleanup_status}" \
        "${launch_observed}" "${oracle_log_found}" "${oracle_log_preserved}" \
        "${oracle_discovery_status}" "${completion_marker_found}" "${schema_record_found}" \
        "${gamescope_log_found}" "${ini_found}" "${prefs_found}" \
        "${required_artifacts_valid}" "${runtime_cleanup_complete}")"
    refr_secure_write_verified "${capture_directory}/RunnerMetadata.json" \
        "${capture_directory}" "${capture_directory_snapshot}" "${content}"
}

refr_write_early_failure_metadata()
{
    # Before the launch boundary, the caller may not have initialized any
    # runtime inputs.  Preserve a small, explicit non-success record when the
    # capture child and its identity snapshot already exist; never pretend
    # that a refused preflight was a launched capture.
    if [[ -z "${capture_directory:-}" || -z "${capture_directory_snapshot:-}" ]]; then
        return 1
    fi
    exe_hash="${exe_hash:-}"
    address_hash="${address_hash:-}"
    capture_complete=false
    manifest_complete=false
    run_failure_stage="${termination_reason:-preflight-abort}"
    launcher_status="${launcher_status:-125}"
    cleanup_status="${cleanup_status:-125}"
    launch_observed=0
    oracle_log_found="${oracle_log_found:-0}"
    oracle_log_preserved="${oracle_log_preserved:-0}"
    oracle_discovery_status="${oracle_discovery_status:-not-started}"
    completion_marker_found="${completion_marker_found:-0}"
    schema_record_found="${schema_record_found:-0}"
    gamescope_log_found="${gamescope_log_found:-0}"
    ini_found="${ini_found:-0}"
    prefs_found="${prefs_found:-0}"
    required_artifacts_valid=0
    runtime_cleanup_complete="${runtime_cleanup_complete:-0}"
    if refr_write_metadata; then
        refr_write_manifest || true
    fi
}

finalize_capture()
{
    set +e
    trap - INT TERM
    cleanup

    if [[ "${gamescope_output_file}" == "${runtime_root}/"* &&
        ! -L "${gamescope_output_file}" ]] &&
        gamescope_output_identity="$(security snapshot-private-file "${gamescope_output_file}" 2>/dev/null)"; then
        gamescope_output_hash="$(sha256sum "${gamescope_output_file}" 2>/dev/null)"
        gamescope_output_hash="${gamescope_output_hash%% *}"
        if security secure-copy-private "${gamescope_output_file}" "${gamescope_log}" \
            "${capture_directory}" "${capture_directory_snapshot}" \
            "${gamescope_output_identity}" "${gamescope_output_hash}" >/dev/null 2>&1; then
            gamescope_log_found=1
        fi
    fi

    poll_oracle_log || true
    if [[ "${oracle_log_found}" == 1 ]] &&
        oracle_log_hash="$(sha256sum "${oracle_log_path}" 2>/dev/null)"; then
        oracle_log_hash="${oracle_log_hash%% *}"
        if security secure-copy-private "${oracle_log_path}" "${capture_directory}/GrassOracle.log" \
            "${capture_directory}" "${capture_directory_snapshot}" \
            "${oracle_log_identity}" "${oracle_log_hash}" >/dev/null 2>&1; then
            oracle_log_preserved=1
            if grep -q 'REFR transform capture complete' "${capture_directory}/GrassOracle.log"; then
                completion_marker_found=1
            fi
            if grep -Eq '"schema"[[:space:]]*:[[:space:]]*2' \
                "${capture_directory}/GrassOracle.log"; then
                schema_record_found=1
            fi
        fi
    fi

    if ini_capture_hash="$(sha256sum "${ini_directory}/Skyrim.ini" 2>/dev/null)" &&
        ini_capture_identity="$(security snapshot-private-file "${ini_directory}/Skyrim.ini" 2>/dev/null)"; then
        ini_capture_hash="${ini_capture_hash%% *}"
        if security secure-copy-private "${ini_directory}/Skyrim.ini" "${capture_directory}/Skyrim.ini" \
            "${capture_directory}" "${capture_directory_snapshot}" \
            "${ini_capture_identity}" "${ini_capture_hash}" >/dev/null 2>&1; then
            ini_found=1
        fi
    fi
    if prefs_capture_hash="$(sha256sum "${ini_directory}/SkyrimPrefs.ini" 2>/dev/null)" &&
        prefs_capture_identity="$(security snapshot-private-file "${ini_directory}/SkyrimPrefs.ini" 2>/dev/null)"; then
        prefs_capture_hash="${prefs_capture_hash%% *}"
        if security secure-copy-private "${ini_directory}/SkyrimPrefs.ini" "${capture_directory}/SkyrimPrefs.ini" \
            "${capture_directory}" "${capture_directory_snapshot}" \
            "${prefs_capture_identity}" "${prefs_capture_hash}" >/dev/null 2>&1; then
            prefs_found=1
        fi
    fi

    if [[ "${process_cleanup_complete}" == 1 ]] && remove_runtime_root; then
        runtime_cleanup_complete=1
    else
        runtime_cleanup_complete=0
    fi
    if [[ "${oracle_log_preserved}" == 1 && "${gamescope_log_found}" == 1 &&
        "${ini_found}" == 1 && "${prefs_found}" == 1 ]]; then
        required_artifacts_valid=1
    else
        required_artifacts_valid=0
    fi
    if [[ "${launch_observed}" != 1 ]]; then
        run_failure_stage="not-launched"
    elif [[ "${completion_marker_found}" != 1 ]]; then
        if [[ "${oracle_discovery_status}" == "found" ||
            "${oracle_discovery_status}" == "changed" ]]; then
            run_failure_stage="completion-marker-missing"
        else
            run_failure_stage="oracle-log-${oracle_discovery_status}"
        fi
    elif [[ "${schema_record_found}" != 1 ]]; then
        run_failure_stage="schema-record-missing"
    elif [[ "${required_artifacts_valid}" != 1 ]]; then
        run_failure_stage="required-artifact-invalid"
    elif [[ "${launcher_status}" != 0 || "${cleanup_status}" != 0 ]]; then
        run_failure_stage="cleanup-incomplete"
    elif [[ "${runtime_cleanup_complete}" != 1 ]]; then
        run_failure_stage="cleanup-incomplete"
    else
        run_failure_stage="complete"
    fi
    if [[ "${completion_marker_found}" == 1 && "${schema_record_found}" == 1 &&
        "${required_artifacts_valid}" == 1 && "${launcher_status}" == 0 &&
        "${cleanup_status}" == 0 && "${runtime_cleanup_complete}" == 1 ]]; then
        capture_complete=true
    else
        capture_complete=false
    fi

    manifest_complete=false
    metadata_status=1
    manifest_status=1
    if refr_write_metadata; then
        metadata_status=0
    fi
    if [[ "${metadata_status}" == 0 ]] && refr_write_manifest; then
        manifest_complete=true
        manifest_status=0
    else
        run_failure_stage="manifest-write"
    fi
    if [[ "${manifest_complete}" == true ]]; then
        if refr_write_metadata; then
            metadata_status=0
        else
            metadata_status=1
        fi
        if [[ "${metadata_status}" == 0 ]] && refr_write_manifest; then
            manifest_status=0
        else
            manifest_status=1
            run_failure_stage="manifest-finalize"
        fi
    fi
    if [[ "${metadata_status}" != 0 || "${manifest_status}" != 0 ]]; then
        capture_complete=false
        manifest_complete=false
        if [[ "${run_failure_stage}" == "complete" ]]; then
            run_failure_stage="finalization-write"
        fi
        # Best-effort fallback leaves truthful non-success metadata whenever
        # the private destination remains writable.
        refr_write_metadata >/dev/null 2>&1 || true
        refr_write_manifest >/dev/null 2>&1 || true
    fi
    finalization_status=1
    if [[ "${capture_complete}" == true && "${manifest_complete}" == true &&
        "${metadata_status}" == 0 && "${manifest_status}" == 0 ]]; then
        finalization_status=0
    fi
    set -e
    return "${finalization_status}"
}

cleanup_all()
{
    local status=$?
    trap - EXIT INT TERM
    if [[ "${finalization_done:-0}" == 1 ]]; then
        return "${status}"
    fi
    if [[ "${launch_observed:-0}" == 1 ]] && declare -F finalize_capture >/dev/null 2>&1; then
        finalization_started=1
        finalize_capture >/dev/null 2>&1 || true
        finalization_done=1
    else
        if declare -F cleanup >/dev/null 2>&1; then
            cleanup >/dev/null 2>&1 || true
        fi
        if [[ "${process_cleanup_complete:-0}" == 1 ]] &&
            remove_runtime_root >/dev/null 2>&1; then
            runtime_cleanup_complete=1
        fi
        refr_write_early_failure_metadata >/dev/null 2>&1 || true
    fi
    return "${status}"
}

handle_signal()
{
    local signal="$1"
    local signal_status=130
    [[ "${signal}" == TERM ]] && signal_status=143
    trap - INT TERM
    if [[ "${finalization_done:-0}" == 1 ]]; then
        exit "${signal_status}"
    fi
    termination_reason="signal-${signal}"
    if [[ "${launch_observed:-0}" == 1 ]] && declare -F finalize_capture >/dev/null 2>&1; then
        finalization_started=1
        finalize_capture >/dev/null 2>&1 || true
        finalization_done=1
    elif declare -F cleanup >/dev/null 2>&1; then
        cleanup >/dev/null 2>&1 || true
        if [[ "${process_cleanup_complete:-0}" == 1 ]] &&
            remove_runtime_root >/dev/null 2>&1; then
            runtime_cleanup_complete=1
        fi
        refr_write_early_failure_metadata >/dev/null 2>&1 || true
    fi
    exit "${signal_status}"
}

trap cleanup_all EXIT
trap 'handle_signal INT' INT
trap 'handle_signal TERM' TERM
