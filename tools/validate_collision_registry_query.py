#!/usr/bin/env python3
"""Validate one bounded Proton ``reg.exe query`` stream.

The stream is intentionally consumed from stdin so the caller can connect a
descriptor-safe child pipe.  No query text is emitted or persisted by this
validator; only its exit status crosses the prelaunch boundary.
"""

from __future__ import annotations

import argparse
import re
import sys


MAX_QUERY_BYTES = 65_536
MAX_EXPECTED_PATH = 32_767
ROW = re.compile(r"^[ \t]*([^\r\n]+?)[ \t]{2,}(REG_[A-Za-z0-9_]+)[ \t]{2,}(.*)$")

# These are a private process-boundary protocol, not JSON or public artifact
# fields.  They deliberately fit below the shell wrapper's 125 sentinel and
# keep the diagnostic independent of any query text.
STATUS_EMPTY = 3
STATUS_DECODE_FORMAT = 4
STATUS_ROW_COUNT = 5
STATUS_NAME_TYPE = 6
STATUS_VALUE_MISMATCH = 7
STATUS_TRAVERSAL = 8
STATUS_OVERSIZE = 9


class QueryRefusal(ValueError):
    """A bounded, privacy-preserving validator refusal."""

    def __init__(self, status: int) -> None:
        super().__init__()
        self.status = status


def decode_candidates(data: bytes) -> list[str]:
    decoded: list[str] = []
    for encoding in ("utf-8-sig", "utf-16", "utf-16le"):
        try:
            text = data.decode(encoding)
        except UnicodeDecodeError:
            continue
        if text not in decoded:
            decoded.append(text)
    return decoded


def validate_query_bytes(data: bytes, expected_path: str) -> None:
    if not data:
        raise QueryRefusal(STATUS_EMPTY)
    if len(data) > MAX_QUERY_BYTES:
        raise QueryRefusal(STATUS_OVERSIZE)
    if not expected_path or len(expected_path) > MAX_EXPECTED_PATH:
        raise ValueError("expected path is outside its bound")
    if any(ord(char) < 0x20 or ord(char) == 0x7F for char in expected_path):
        raise ValueError("expected path contains control data")

    # Keep the accepted encodings and exact row semantics aligned with the
    # established large-reference ``write_registry_and_verify`` helper.  This
    # standalone stream boundary exists only because the collision runner has
    # no prefix-directory helper process and must keep its query pipe FD-safe.
    rows: list[tuple[str, str, str]] = []
    candidates = decode_candidates(data)
    if not candidates:
        raise QueryRefusal(STATUS_DECODE_FORMAT)
    malformed = False
    for text in candidates:
        for line in text.splitlines():
            stripped = line.strip()
            if not stripped or stripped.startswith("HKEY_"):
                continue
            match = ROW.fullmatch(line)
            if match is None:
                # Ignore ordinary reg.exe decoration, but never allow a
                # malformed or differently cased value row to disappear.
                folded = stripped.casefold()
                if "installed path" in folded or "reg_" in folded:
                    malformed = True
                continue
            rows.append((match.group(1), match.group(2), match.group(3)))

    if malformed:
        raise QueryRefusal(STATUS_DECODE_FORMAT)
    if len(rows) != 1:
        raise QueryRefusal(STATUS_ROW_COUNT)
    name, value_type, value = rows[0]
    if name != "installed path" or value_type != "REG_SZ":
        raise QueryRefusal(STATUS_NAME_TYPE)
    if any(part == ".." for part in value.replace("/", "\\").split("\\")):
        raise QueryRefusal(STATUS_TRAVERSAL)
    if not value or value != expected_path:
        raise QueryRefusal(STATUS_VALUE_MISMATCH)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser()
    parser.add_argument("expected_path")
    return parser


def main() -> int:
    args = build_parser().parse_args()
    data = sys.stdin.buffer.read(MAX_QUERY_BYTES + 1)
    validate_query_bytes(data, args.expected_path)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except QueryRefusal as error:
        raise SystemExit(error.status)
    except (OSError, ValueError, UnicodeError):
        # Invocation/expected-path failures are intentionally not confused
        # with stream categories.  Do not echo query text or private values.
        raise SystemExit(2)
