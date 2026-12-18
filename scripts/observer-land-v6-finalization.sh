#!/usr/bin/env bash

# Process-free finalization boundary for the v6 native log.  The caller has
# already held the capture directory and completed cleanup/retention.  This
# helper validates the terminal first, then validates the corresponding full
# log through the strict normalizer before publishing either typed artifact.
# The two owner-exclusive files are individually atomic; they are not claimed
# to be one multi-file filesystem transaction.

observer_native_outcome_set_v6_diagnostic_refused()
{
    OBSERVER_NATIVE_OUTCOME_STAGE=terminal
    OBSERVER_NATIVE_OUTCOME_REASON=valid-terminal-refused
    OBSERVER_NATIVE_OUTCOME_PRESERVE_TERMINAL_REASON=1
}

observer_finalize_land_v6_terminal()
{
    local terminal_payload=""
    local envelope_payload=""
    local terminal_status=""
    local terminal_json_path="${terminal_json:-${capture_directory}/LandTerminal.json}"

    if ! terminal_payload="$(python3 -I "${normalizer}" --terminal \
        --input "${raw_log}" --expected-run "${role}" --validate-only)"; then
        observer_native_outcome_set_progress native-log native-log-refused || true
        return 1
    fi
    if ! terminal_status="$(printf '%s\n' "${terminal_payload}" | \
        python3 -c 'import json,sys; print(json.load(sys.stdin)["status"])')"; then
        observer_native_outcome_set_progress native-log native-log-refused || true
        return 1
    fi
    if [[ "${terminal_status}" == complete ]]; then
        if ! envelope_payload="$(python3 -I "${normalizer}" \
            --input "${raw_log}" --validate-only)"; then
            observer_native_outcome_set_progress native-log native-log-refused || true
            return 1
        fi
    else
        # A refusal envelope is a separate strict operation.  It requires the
        # same terminal identity/run validation and rejects complete logs.
        if ! envelope_payload="$(python3 -I "${normalizer}" \
            --refusal-envelope --input "${raw_log}" --expected-run "${role}" \
            --validate-only)"; then
            observer_native_outcome_set_progress native-log native-log-refused || true
            return 1
        fi
    fi
    if ! printf '%s\n' "${terminal_payload}" | python3 -I "${normalizer}" \
        --publish-validated --output "${terminal_json_path}"; then
        observer_native_outcome_set_progress publication publication-failed || true
        return 1
    fi
    if ! printf '%s\n' "${envelope_payload}" | python3 -I "${normalizer}" \
        --publish-validated --output "${capture_directory}/LandEnvelope.json"; then
        observer_native_outcome_set_progress publication publication-failed || true
        return 1
    fi
    if [[ "${terminal_status}" != complete ]]; then
        observer_native_outcome_set_v6_diagnostic_refused
        echo "LAND probe ended in a valid typed diagnostic refusal; no observations promoted" >&2
        return 1
    fi
    runner_final_success=1
    echo "LAND texture v6 native run completed: ${capture_directory}"
    return 0
}
