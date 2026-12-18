#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
runner="${project_root}/scripts/run-oracle-collision-isolated.sh"
temporary="$(mktemp -d)"
trap 'rm -rf "${temporary}"' EXIT

if "${runner}" meshes/test.nif captures/private/test --capture-loaded-window --diagnose-process-ownership \
    >"${temporary}/both.out" 2>"${temporary}/both.err"; then
    echo "runner accepted mutually exclusive modes" >&2
    exit 1
fi
if ! grep -q "usage:" "${temporary}/both.err"; then
    echo "runner did not reject multiple optional modes" >&2
    exit 1
fi

for mode in \
    --capture-loaded-window \
    --capture-motion-set-rotation-window \
    --capture-motion-set-rotation-experiment \
    --capture-owner-rotation-trace \
    --diagnose-process-ownership; do
    if "${runner}" meshes/test.nif "captures/private/setup-matrix-${mode#--}" \
        --prelaunch-setup-only "${mode}" \
        >"${temporary}/setup-${mode#--}.out" 2>"${temporary}/setup-${mode#--}.err"; then
        echo "runner accepted setup-only with ${mode}" >&2
        exit 1
    fi
    if ! grep -q "cannot be combined" "${temporary}/setup-${mode#--}.err"; then
        echo "runner did not reject setup-only with ${mode}" >&2
        exit 1
    fi
done

if "${runner}" meshes/test.nif captures/private/setup-staging-only-conflict \
    --prelaunch-staging-only --prelaunch-setup-only \
    >"${temporary}/staging-setup.out" 2>"${temporary}/staging-setup.err"; then
    echo "runner accepted staging-only with setup-only" >&2
    exit 1
fi
if ! grep -q "prelaunch setup-only cannot be combined" "${temporary}/staging-setup.err"; then
    echo "runner did not reject staging-only with setup-only" >&2
    exit 1
fi
if "${runner}" meshes/test.nif captures/private/staging-only-capture-conflict \
    --prelaunch-staging-only --capture-motion-set-rotation-experiment \
    >"${temporary}/staging-capture.out" 2>"${temporary}/staging-capture.err"; then
    echo "runner accepted staging-only with capture mode" >&2
    exit 1
fi
if ! grep -q "prelaunch staging-only cannot be combined" "${temporary}/staging-capture.err"; then
    echo "runner did not reject staging-only with capture mode" >&2
    exit 1
fi

if "${runner}" meshes/test.nif captures/private/controlled-model-without-stage \
    --stage-controlled-owner-model \
    >"${temporary}/controlled-model-alone.out" 2>"${temporary}/controlled-model-alone.err"; then
    echo "runner accepted controlled-model staging without staging-only" >&2
    exit 1
fi
if ! grep -q "requires --prelaunch-staging-only" "${temporary}/controlled-model-alone.err"; then
    echo "runner did not reject controlled-model staging without staging-only" >&2
    exit 1
fi

if ! grep -q 'prelaunch_staging_only=0' "${runner}" ||
    ! grep -q -- '--prelaunch-staging-only' "${runner}" ||
    ! grep -q -- '--stage-controlled-owner-model' "${runner}" ||
    ! grep -q 'controlled_model_stage_mode' "${runner}" ||
    ! grep -q 'observer_complete_collision_staging_only' "${runner}"; then
    echo "runner lacks the bounded staging-only branch" >&2
    exit 1
fi
staging_only_line="$(grep -n 'if \[\[ "\${prelaunch_staging_only}" == 1 \]\]' "${runner}" | tail -n 1 | cut -d: -f1)"
gamescope_line="$(grep -n 'observer_exec_without_sensitive_fds "\${gamescope_bin}"' "${runner}" | head -n 1 | cut -d: -f1)"
if [[ -z "${staging_only_line}" || -z "${gamescope_line}" ||
    "${staging_only_line}" -ge "${gamescope_line}" ]]; then
    echo "staging-only branch is not before Gamescope execution" >&2
    exit 1
fi
if ! grep -q 'OBSERVER_NATIVE_OUTCOME_ENABLED=0' "${project_root}/scripts/observer-collision-runner-lifecycle.sh" ||
    ! grep -q "Collision loader prelaunch staging completed" "${project_root}/scripts/observer-collision-runner-lifecycle.sh"; then
    echo "staging-only branch does not disable native success telemetry" >&2
    exit 1
fi

if ! grep -q 'controlled owner-rotation trace is pinned to pine05' "${runner}" ||
    ! grep -q 'capture_owner_rotation_trace' "${runner}"; then
    echo "runner lacks the pre-capture wrong-fixture trace gate" >&2
    exit 1
fi

abi_capture="captures/private/setup-matrix-abi-observer"
if "${runner}" meshes/test.nif "${abi_capture}" \
    --prelaunch-setup-only --capture-motion-set-rotation-abi-observer \
    >"${temporary}/setup-abi-observer.out" 2>"${temporary}/setup-abi-observer.err"; then
    echo "runner accepted the rejected ABI observer mode" >&2
    exit 1
fi
if ! grep -q "unwind_metadata_unproven" "${temporary}/setup-abi-observer.err" ||
    ! grep -q -- "--capture-motion-set-rotation-experiment" "${temporary}/setup-abi-observer.err"; then
    echo "runner did not reject ABI observer mode with the stable admission reason" >&2
    exit 1
fi
if [[ -e "${abi_capture}" || -L "${abi_capture}" ]]; then
    echo "rejected ABI observer mode created setup output" >&2
    exit 1
fi

if grep -Eq 'GRASS_ORACLE_PRIVATE_SET_ROTATION_ABI_OBSERVER=' "${runner}"; then
    echo "runner retained an executable ABI-observer environment assignment" >&2
    exit 1
fi
if ! grep -q -- '-u GRASS_ORACLE_PRIVATE_SET_ROTATION_ABI_OBSERVER' "${runner}"; then
    echo "runner does not scrub inherited ABI-observer environment" >&2
    exit 1
fi
if ! GRASS_ORACLE_PRIVATE_SET_ROTATION_ABI_OBSERVER=1 env -u \
    GRASS_ORACLE_PRIVATE_SET_ROTATION_ABI_OBSERVER \
    python3 -c 'import os, sys; sys.exit(1 if os.environ.get("GRASS_ORACLE_PRIVATE_SET_ROTATION_ABI_OBSERVER") else 0)'; then
    echo "env scrub did not remove inherited ABI-observer enable" >&2
    exit 1
fi
if grep -q 'cmake -E copy' "${runner}"; then
    echo "runner retained pathname capture publication" >&2
    exit 1
fi
if ! grep -q 'prelaunch_setup_writer_sha256="86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39"' "${runner}" ||
    ! grep -q 'native_outcome_writer_sha256="4e1387232a88acfb936f16f40962021dc7533a6ea6669d45bee5952d572f8d0b"' "${runner}"; then
    echo "runner lacks pinned telemetry publisher identities" >&2
    exit 1
fi
publisher_lifecycle="${project_root}/scripts/observer-collision-runner-lifecycle.sh"
publisher_helper="${project_root}/scripts/observer-collision-prelaunch-setup.sh"
if ! grep -q 'observer_exec_authenticated_python_source' "${publisher_lifecycle}" ||
    ! grep -q 'observer_exec_authenticated_python_source' "${publisher_helper}" ||
    grep -q 'exec python3 "${prelaunch_setup_writer}' "${publisher_helper}" ||
    grep -q 'exec python3 "${native_outcome_writer}' "${publisher_lifecycle}"; then
    echo "runner does not use the authenticated in-memory telemetry publisher boundary" >&2
    exit 1
fi
if ! grep -q 'capture_manifest_tool' "${runner}" ||
    ! grep -q 'descriptor-bound artifact/manifest transaction failed' "${runner}"; then
    echo "runner is missing descriptor-bound final publication" >&2
    exit 1
fi
if ! grep -q 'expected_plugin_hash="400112f112e27d1388eca868a29a9205ccdd2e24b0884b52753ff2205c38c766"' "${runner}" ||
    ! grep -q 'plugin_source_hash_before}" != "${expected_plugin_hash}' "${runner}" ||
    ! grep -q 'overlay_plugin_hash_after}" != "${expected_plugin_hash}' "${runner}"; then
    echo "runner does not bind source and staged plugin to the audited hash" >&2
    exit 1
fi
if grep -q 'expected_plugin_hash="65ae0ae6f1218aee1be6f28c602f636f5a47333bbd53e9dd55bffa7198b28e6e"' "${runner}"; then
    echo "runner still audits the historical schema-21 plugin identity" >&2
    exit 1
fi
if ! grep -q 'capture_validation_tool' "${runner}" ||
    ! grep -q 'descriptor-bound schema-22/schema-23/schema-24 validation failed' "${runner}"; then
    echo "runner is missing held-capture semantic validation" >&2
    exit 1
fi
if ! grep -q -- '--capture-owner-rotation-trace' "${runner}" ||
    ! grep -q 'GRASS_ORACLE_PRIVATE_SET_ROTATION_TRACE_DISCRIMINATOR' "${runner}" ||
    ! grep -q 'controlled_trace_hash="2ca6649a02b1e3edb4a8075c449a176ae08d983f482199e106741b32d4df40b1"' "${runner}"; then
    echo "runner is missing the authenticated controlled trace mode" >&2
    exit 1
fi
manifest_hash="$(sha256sum "${project_root}/tools/write_collision_capture_manifest.py" | cut -d' ' -f1)"
if ! grep -q "expected_capture_manifest_sha256=\"${manifest_hash}\"" "${runner}"; then
    echo "runner manifest publisher pin is stale" >&2
    exit 1
fi
validation_hash="$(sha256sum "${project_root}/tools/validate_collision_capture.py" | cut -d' ' -f1)"
if ! grep -q "expected_capture_validation_sha256=\"${validation_hash}\"" "${runner}"; then
    echo "runner held-capture validator pin is stale" >&2
    exit 1
fi
publication_failure_line="$(grep -n 'descriptor-bound artifact/manifest transaction failed' "${runner}" | cut -d: -f1)"
validation_failure_line="$(grep -n 'descriptor-bound schema-22/schema-23/schema-24 validation failed' "${runner}" | cut -d: -f1)"
success_outcome_line="$(grep -n 'observer_write_native_outcome 0 0 0' "${runner}" | tail -n 1 | cut -d: -f1)"
if [[ -z "${publication_failure_line}" || -z "${validation_failure_line}" ||
    -z "${success_outcome_line}" ||
    "${publication_failure_line}" -ge "${validation_failure_line}" ||
    "${validation_failure_line}" -ge "${success_outcome_line}" ]]; then
    echo "publication or held-capture validation failure can reach success telemetry" >&2
    exit 1
fi

if "${runner}" meshes/test.nif captures/private/setup-duplicate \
    --capture-motion-set-rotation-experiment \
    --capture-motion-set-rotation-experiment \
    >"${temporary}/duplicate.out" 2>"${temporary}/duplicate.err"; then
    echo "runner accepted a duplicate mode" >&2
    exit 1
fi
if ! grep -q "duplicate optional mode" "${temporary}/duplicate.err"; then
    echo "runner did not reject a duplicate mode" >&2
    exit 1
fi

if "${runner}" meshes/test.nif captures/private/test --unknown-mode \
    >"${temporary}/unknown.out" 2>"${temporary}/unknown.err"; then
    echo "runner accepted an unknown mode" >&2
    exit 1
fi
if ! grep -q "unknown optional capture mode" "${temporary}/unknown.err"; then
    echo "runner did not reject an unknown mode" >&2
    exit 1
fi

echo "Oracle collision mode validation passed"
