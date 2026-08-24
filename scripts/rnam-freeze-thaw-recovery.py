#!/usr/bin/env python3
"""Manager-owned descriptor-relative recovery for the RNAM fixture reader."""

from __future__ import annotations

import importlib.util
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("ogc_rnam_transport", ROOT / "tools" / "rnam_freeze_snapshot.py")
assert SPEC is not None and SPEC.loader is not None
TRANSPORT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(TRANSPORT)


if __name__ == "__main__":
    raise SystemExit(TRANSPORT.recovery_main_from_env())
