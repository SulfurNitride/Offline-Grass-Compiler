#!/usr/bin/env bash

# Version-specific, process-free v7 finalization boundary.  The caller must
# have copied the raw log into its private capture directory and completed
# exact cleanup/retention before invoking this function.  Terminal validation
# is deliberately first; the complete/refusal envelope is then validated by
# the same normalizer CLI before either owner-exclusive publication.

observer_finalize_land_v7_terminal()
{
    # rc=0 is a fully validated complete pair; rc=1 is reserved for a fully
    # validated native refusal pair. Other values are publication/validation
    # failures and must never be interpreted as a valid refusal by callers.
    local finalizer_terminal_failure=2
    local finalizer_envelope_failure=3
    local terminal_payload=""
    local envelope_payload=""
    local terminal_status=""
    local capture_directory_operational="${OBSERVER_CAPTURE_DIRECTORY_DESCRIPTOR:-${capture_directory}}"
    local terminal_json_path="${terminal_json:-${capture_directory}/LandTerminal.json}"

    if ! terminal_payload="$(python3 -I "${normalizer}" --terminal \
        --input "${raw_log}" --expected-run "${role}" --validate-only)"; then
        return "${finalizer_terminal_failure}"
    fi
    if ! terminal_status="$(printf '%s\n' "${terminal_payload}" | \
        python3 -c 'import json,sys; print(json.load(sys.stdin)["status"])')"; then
        return "${finalizer_terminal_failure}"
    fi
    if [[ "${terminal_status}" == complete ]]; then
        envelope_payload="$(python3 -I "${normalizer}" \
            --input "${raw_log}" --validate-only)" || return "${finalizer_terminal_failure}"
    else
        envelope_payload="$(python3 -I "${normalizer}" \
            --refusal-envelope --input "${raw_log}" --expected-run "${role}" \
            --validate-only)" || return "${finalizer_terminal_failure}"
    fi
    if declare -F capture_publication_boundary >/dev/null 2>&1; then
        capture_publication_boundary || return "${finalizer_terminal_failure}"
    fi
    printf '%s\n' "${terminal_payload}" | python3 -I "${normalizer}" \
        --publish-validated --output "${terminal_json_path}" \
        --directory-fd "${capture_directory_fd}" --directory-device "${capture_directory_device}" \
        --directory-inode "${capture_directory_inode}" || return "${finalizer_terminal_failure}"
    if declare -F capture_publication_boundary >/dev/null 2>&1; then
        capture_publication_boundary || return "${finalizer_terminal_failure}"
    fi
    if declare -F capture_publication_boundary >/dev/null 2>&1; then
        capture_publication_boundary || return "${finalizer_envelope_failure}"
    fi
    printf '%s\n' "${envelope_payload}" | python3 -I "${normalizer}" \
        --publish-validated --output "${capture_directory_operational}/LandEnvelope.json" \
        --directory-fd "${capture_directory_fd}" --directory-device "${capture_directory_device}" \
        --directory-inode "${capture_directory_inode}" || return "${finalizer_envelope_failure}"
    if declare -F capture_publication_boundary >/dev/null 2>&1; then
        capture_publication_boundary || return "${finalizer_envelope_failure}"
    fi
    if [[ "${terminal_status}" != complete ]]; then
        echo "LAND texture v7 ended in a valid typed refusal; no observations promoted" >&2
        return 1
    fi
    runner_final_success=1
    echo "LAND texture v7 finalization completed: ${capture_directory}"
    return 0
}
