#!/usr/bin/env python3
"""Fingerprint the compiler's NDJSON output for scripts/hash-lock.sh.

The MO2 plugin reads these events, so a refactor must not change them. Left
out: progress and phase times, and fields that hold a time, the compiler's
version or the output path. Everything else counts, in order.
"""
import hashlib
import json
import sys

SKIPPED_EVENTS = {"progress", "phase-times"}
SKIPPED_FIELDS = {"compiler_version", "elapsed_seconds", "published_path"}

digest = hashlib.sha256()
with open(sys.argv[1], encoding="utf-8") as lines:
    for line in lines:
        event = json.loads(line)
        kind = event.get("event")
        if kind in SKIPPED_EVENTS:
            continue
        for field in SKIPPED_FIELDS:
            event.pop(field, None)
        if kind == "output":
            event.pop("path", None)
        digest.update(json.dumps(event, sort_keys=True).encode() + b"\n")
print(digest.hexdigest()[:16])
