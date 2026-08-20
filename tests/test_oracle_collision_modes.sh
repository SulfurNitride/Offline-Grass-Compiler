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
