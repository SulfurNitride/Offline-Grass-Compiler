#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ "$#" -lt 2 || "$#" -gt 3 || ! "$1" =~ ^(success|fail-after-freeze|forced-termination|pre-frozen)$ ]]; then
    echo "usage: $0 {success|fail-after-freeze|forced-termination|pre-frozen} WORK_DIR [order-a|order-b]" >&2
    exit 2
fi
order="${3:-order-a}"
if [[ ! "$order" =~ ^order-[ab]$ ]]; then
    echo "graph order must be order-a or order-b" >&2
    exit 2
fi
exec python3 "${project_root}/tools/rnam_graph_snapshot.py" harness \
    --scenario "$1" --work-dir "$2" --order "$order"
