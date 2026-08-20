#!/usr/bin/env python3
"""Summarize a private GrassOracle log without reproducing raw game data."""

from __future__ import annotations

import argparse
import hashlib
import json
import re
from pathlib import Path


CANDIDATE = re.compile(
    r"Stage1 candidate seq=(?P<seq>\d+).*? "
    r"form=(?P<form>[0-9A-F]{8}) "
    r"xyz=\((?P<xyz>[^)]+)\) "
    r"normal=\((?P<normal>[^)]+)\) "
    r"ranges=\((?P<ranges>[^)]+)\) "
    r"flags=(?P<flags>[0-9A-F]{8})"
)
COMMIT = re.compile(
    r"Stage1 commit seq=(?P<seq>\d+).*? "
    r"form=(?P<form>[0-9A-F]{8}) "
    r"word-index=(?P<word_index>\d+) "
    r"words=(?P<words>(?:[0-9A-F]{4} ?){16})"
)
ENTRY = re.compile(r"Stage1 entry seq=(\d+)")
COMPLETE = re.compile(
    r"Stage-1 capture complete: entries=(?P<entries>\d+) "
    r"candidates=(?P<candidates>\d+) commits=(?P<commits>\d+) "
    r"limit=(?P<limit>\d+)"
)


def canonical_record(kind: str, match: re.Match[str]) -> str:
    fields = match.groupdict()
    ordered = [f"{key}={fields[key].strip()}" for key in fields]
    return f"{kind} " + " ".join(ordered)


def summarize(log_path: Path) -> dict[str, object]:
    text = log_path.read_text(encoding="utf-8", errors="strict")
    candidates = [canonical_record("candidate", match) for match in CANDIDATE.finditer(text)]
    commits = [canonical_record("commit", match) for match in COMMIT.finditer(text)]
    canonical = "\n".join(candidates + commits).encode("utf-8")
    completion = COMPLETE.search(text)
    return {
        "log": str(log_path),
        "logged_entries": len(ENTRY.findall(text)),
        "logged_candidates": len(candidates),
        "logged_commits": len(commits),
        "completion": (
            {key: int(value) for key, value in completion.groupdict().items()}
            if completion
            else None
        ),
        "canonical_sha256": hashlib.sha256(canonical).hexdigest(),
        "first_candidate": candidates[0] if candidates else None,
        "first_commit": commits[0] if commits else None,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    print(json.dumps(summarize(args.log), indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
