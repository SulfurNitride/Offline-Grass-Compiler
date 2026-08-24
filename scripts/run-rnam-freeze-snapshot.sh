#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ "$#" -ne 2 || ! "$1" =~ ^(success|fail-after-freeze|forced-termination|pre-frozen)$ ]]; then
    echo "usage: $0 {success|fail-after-freeze|forced-termination|pre-frozen} WORK_DIR" >&2
    exit 2
fi
exec python3 "${project_root}/tools/rnam_freeze_snapshot.py" harness \
    --scenario "$1" --work-dir "$2"
